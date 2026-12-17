#ifndef WARTHOG_QUEUE_FOCAL_QUEUE_H
#define WARTHOG_QUEUE_FOCAL_QUEUE_H

/// @file pqueue.h
///
/// A min priority queue. Loosely based on an implementation from HOG
/// by Nathan Sturtevant.
///
/// @author Ryan Hechenberger
/// @date 2026-12-15

#include <warthog/forward.h>

#include "pairing_heap.h"
#include <warthog/search/search_node.h>
#include <warthog/util/cast.h>

#include <cassert>
#include <vector>
#include <algorithm>
#include <type_traits>

namespace warthog::queue
{

struct focal_tree_node
{
	pairing_heap_value<double> open_list; // shares two heaps
	pairing_heap_value<double> focal_list;
	util::pointer_tagging_lsb node;
};

template <typename CostFunctor>
struct focal_negate_cost : CostFunctor
{
	using CostFunctor::CostFunctor;
	auto operator()(const auto& v) const
	{
		return -static_cast<const CostFunctor&>(*this)(v);
	}
};

template <typename OpenCost = search::search_node_get_f, typename FocalCost = focal_negate_cost<search::search_node_get_g>>
class focal_queue
{
public:
	using tree_node = focal_tree_node;

	static constexpr pairing_heap_value<double>& get_open_list(tree_node& n) noexcept
	{
		return n.open_list;
	}
	static constexpr pairing_heap_value<double>& get_focal_list(tree_node& n) noexcept
	{
		return n.focal_list;
	}

	focal_queue(double w_value, OpenCost open_cost = {}, FocalCost focal_cost = {}, unsigned int size = 1024)
		: focal_w_{w_value}, open_cost_{std::move(open_cost)}, focal_cost_{std::move(focal_cost)}
		
	{
		elems_.reserve(size);
	}
	focal_queue()
		: focal_queue(1.0)
	{ }

	double get_w_value() const noexcept
	{
		return focal_w_;
	}
	void set_w_value(double w) noexcept
	{
		focal_w_ = w;
	}

	// removes all elements from the pqueue
	void
	clear()
	{
		min_f_ = 0.0;
		open_root_ = pairing_heap_id::none();
		wopen_root_ = pairing_heap_id::none();
		focal_root_ = pairing_heap_id::none();
		size_ = 0;
		elems_.clear();
		reuse_.clear();
	}

	// reprioritise the specified element (up or down)
	void
	increase_priority(search::search_node* val)
	{
		assert(contains(val));
		pairing_heap_id i = static_cast<pairing_heap_id>(val->get_priority());
		tree_node& n = elems_[(uint32_t)i];
		node_set_value_(*val, n);
		if (n.node.value<1>() == 0) {
			// open list
			open_root_ = pairing_heap_increase_priority(open_root_, i, &n.open_list, elems_ | std::views::transform(get_open_list));
		} else {
			// focal list
			wopen_root_ = pairing_heap_increase_priority(wopen_root_, i, &n.open_list, elems_ | std::views::transform(get_open_list));
			pairing_heap_id nr = pairing_heap_remove(focal_root_, i, &n.focal_list, elems_ | std::views::transform(get_focal_list));
			focal_root_ = pairing_heap_merge(nr, &elems_[(uint32_t)nr].focal_list, i, &n.focal_list, elems_ | std::views::transform(get_focal_list)).first;
		}
	}

	void
	decrease_priority(search::search_node* val)
	{
		assert(contains(val));
		pairing_heap_id i = static_cast<pairing_heap_id>(val->get_priority());
		tree_node& n = elems_[(uint32_t)i];
		node_set_value_(*val, n);
		if (n.node.value<1>() == 0) {
			// open list
			pairing_heap_id nr = pairing_heap_remove(open_root_, i, &n.open_list, elems_ | std::views::transform(get_open_list));
			open_root_ = pairing_heap_merge(nr, &elems_[(uint32_t)nr].open_list, i, &n.open_list, elems_ | std::views::transform(get_open_list)).first;
		} else {
			// focal list
			pairing_heap_id nr = pairing_heap_remove(wopen_root_, i, &n.open_list, elems_ | std::views::transform(get_open_list));
			wopen_root_ = pairing_heap_merge(nr, &elems_[(uint32_t)nr].open_list, i, &n.open_list, elems_ | std::views::transform(get_open_list)).first;
			nr = pairing_heap_remove(focal_root_, i, &n.focal_list, elems_ | std::views::transform(get_focal_list));
			focal_root_ = pairing_heap_merge(nr, &elems_[(uint32_t)nr].focal_list, i, &n.focal_list, elems_ | std::views::transform(get_focal_list)).first;
		}
	}

	// add a new element to the pqueue
	void
	push(search::search_node* val)
	{
		assert(!contains(val));
		auto [i,n] = new_node_(val);
		node_set_value_(*val, *n);
		n->node.set(val);

		if (focal_root_.is_none())
		{
			// empty focal, push to focal
			min_f_ = n->open_list.get_value();
		}

		if (n->open_list.get_value() <= focal_w_ * min_f_)
		{
			// inside FOCAL
			push_focal_(i, n);
		} else {
			push_open_(i, n);
		}
		assert(!focal_root_.is_none());
		size_ += 1;
	}

	// remove the top element from the pqueue
	search::search_node*
	pop()
	{
		if (!update_focal_())
			return nullptr;
		assert(!focal_root_.is_none());
		pairing_heap_id i = pop_focal_();
		delete_elem_(i);
		tree_node& n = elems_[(uint32_t)i];
		size_ -= 1;
		search::search_node* ans = static_cast<search::search_node*>( n.node.ptr<1>() );
		assert(contains(ans));
		ans->set_priority(warthog::INF32); // for contains function
		return ans;
	}

	// @return true if heap contains search node @param n
	// and return false if it does not
	bool
	contains(search::search_node* n)
	{
		uint32_t index = n->get_priority();
		return index != warthog::INF32;
	}

	// retrieve the top element without removing it
	search::search_node*
	peek()
	{
		update_focal_();
		return !focal_root_.is_none() ? static_cast<search::search_node*>(elems_[(uint32_t)focal_root_].node.ptr<1>()) : nullptr;
	}

	uint32_t
	size() const
	{
		return size_;
	}

	bool
	is_minqueue() const
	{
		return true;
	}

	int get_heap_ops() const
	{
		return 0;
	}

	size_t
	mem()
	{
		return 0;
	}

protected:
	void push_focal_(pairing_heap_id i, tree_node* n)
	{
		assert(n->node.value<1>() == 0);
		n->node.value<1>(1); // set in focal bool
		assert(focal_root_.is_none() == wopen_root_.is_none());
		// focal_root_ and wopen_root_ are either both empty or both not empty
		if (!focal_root_.is_none()) {
			n->focal_list.set_child(pairing_heap_id::none());
			n->open_list.set_child(pairing_heap_id::none());
			focal_root_ = pairing_heap_merge(focal_root_, i, elems_ | std::views::transform(get_focal_list)).first;
			wopen_root_ = pairing_heap_merge(wopen_root_, i, elems_ | std::views::transform(get_open_list)).first;
		} else {
			n->focal_list.clear();
			n->open_list.clear();
			focal_root_ = i;
			wopen_root_ = i;
		}
	}
	pairing_heap_id pop_focal_()
	{
		assert(!focal_root_.is_none());
		pairing_heap_id i = focal_root_;
		tree_node& n = elems_[(uint32_t)i];
		assert(n.node.value<1>() == 1);
		// n->node.value<1>(0); // set in focal bool
		if (!n.focal_list.get_child().is_none()) {
			focal_root_ = pairing_heap_merge_siblings(n.focal_list.get_child(), elems_ | std::views::transform(get_focal_list)).first;
			wopen_root_ = pairing_heap_remove(wopen_root_, i, &n.open_list, elems_ | std::views::transform(get_open_list));
		} else {
			focal_root_ = pairing_heap_id::none();
			wopen_root_ = pairing_heap_id::none();
		}
		return i;
	}

	void push_open_(pairing_heap_id i, tree_node* n)
	{
		assert(n->node.value<1>() == 0);
		if (!open_root_.is_none()) {
			n->open_list.set_child(pairing_heap_id::none());
			open_root_ = pairing_heap_merge(open_root_, i, elems_ | std::views::transform(get_open_list)).first;
		} else {
			n->open_list.clear();
			open_root_ = i;
		}
	}
	pairing_heap_id pop_open_()
	{
		assert(!open_root_.is_none());
		pairing_heap_id i = open_root_;
		tree_node& n = elems_[(uint32_t)i];
		assert(n.node.value<1>() == 0);
		// n->node.value<1>(0); // set in focal bool
		if (!n.open_list.get_child().is_none()) {
			open_root_ = pairing_heap_merge_siblings(n.open_list.get_child(), elems_ | std::views::transform(get_open_list)).first;
		} else {
			open_root_ = pairing_heap_id::none();
		}
		return i;
	}

	bool update_focal_()
	{
		if (focal_root_.is_none()) {
			// force update
			if (open_root_.is_none()) {
				// empty list, do nothing
				assert(size_ == 0);
				return false;
			}
			min_f_ = elems_[(uint32_t)open_root_].open_list.get_value();
		} else {
			// update min_f
			assert(!wopen_root_.is_none());
			min_f_ = elems_[(uint32_t)wopen_root_].open_list.get_value();
		}
		double range = focal_w_ * min_f_;
		for (pairing_heap_id open_i = open_root_; !open_i.is_none(); open_i = open_root_) {
			// while nodes in open
			auto& n = elems_[(uint32_t)open_i];
			if (n.open_list.get_value() > range)
				break; // no more elements to move
			// move to FOCAL
			auto r[[maybe_unused]] = pop_open_();
			assert(r == open_i);
			push_focal_(open_i, &n);
		}
		return true;
	}

private:
	double focal_w_ = 1.0;
	double min_f_ = 0.0;
	pairing_heap_id focal_root_ = pairing_heap_id::none();
	pairing_heap_id wopen_root_ = pairing_heap_id::none();
	pairing_heap_id open_root_ = pairing_heap_id::none();
	uint32_t size_ = 0;
	std::vector<tree_node> elems_;
	std::vector<pairing_heap_id> reuse_;
	[[no_unique_address]] OpenCost open_cost_;
	[[no_unique_address]] FocalCost focal_cost_;

	void node_set_value_(search::search_node& n, tree_node& t)
	{
		t.open_list.set_value(open_cost_(n));
		t.focal_list.set_value(focal_cost_(n));
	}

	std::pair<pairing_heap_id, tree_node*> new_node_(search::search_node* n)
	{
		pairing_heap_id i = new_elem_();
		tree_node& t = elems_[(uint32_t)i];
		n->set_priority((uint32_t)i);
		return {i, &t};
	}
	pairing_heap_id new_elem_()
	{
		if (!reuse_.empty()) {
			pairing_heap_id e = reuse_.back();
			reuse_.pop_back();
			return e;
		}
		elems_.emplace_back();
		return pairing_heap_id(elems_.size() - 1);
	}
	void delete_elem_(pairing_heap_id i)
	{
		reuse_.push_back(i);
	}
};

}

#endif // WARTHOG_QUEUE_FOCAL_QUEUE_H
