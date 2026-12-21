#ifndef WARTHOG_QUEUE_PAIRING_QUEUE_H
#define WARTHOG_QUEUE_PAIRING_QUEUE_H

/// @file pairing_queue.h
///
/// A priorirty queue using a pairing heap.
///
/// @author Ryan Hechenberger
/// @date 2026-12-04

#include <warthog/forward.h>

#include "pairing_heap.h"
#include <warthog/search/search_node.h>

#include <algorithm>
#include <cassert>
#include <vector>

namespace warthog::queue
{

/// @brief General purpose priority queue using a pairing heap found in
/// "pairing_heap.h"
/// @tparam Compare priority operator, if first operand has higher priority
/// than second
template<class Compare = std::less<void>>
class pairing_queue
{
public:
	using tree_node = pairing_heap_value<search::search_node*>;

	pairing_queue(Compare cmp, unsigned int size = 1024) : cmp_{std::move(cmp)}
	{
		elems_.reserve(size);
	}

	pairing_queue(unsigned int size = 1024)
	    : pairing_queue(Compare{}, size) { }

	// removes all elements from the pqueue
	void
	clear()
	{
		root_ = pairing_heap_id::none();
		size_ = 0;
		elems_.clear();
		reuse_.clear();
	}

	/// @brief reprioritise the specified element up
	void
	increase_priority(search::search_node* val)
	{
		assert(contains(val));
		pairing_heap_id i = static_cast<pairing_heap_id>(val->get_priority());
		root_ = pairing_heap_increase_priority(root_, i, elems_, cmp_);
	}

	/// @brief reprioritise the specified element down, is slower than
	/// increase_priority
	void
	decrease_priority(search::search_node* val)
	{
		assert(contains(val));
		pairing_heap_id i = static_cast<pairing_heap_id>(val->get_priority());
		auto* n           = &elems_[(uint32_t)i];
		pairing_heap_detach(i, n, elems_);
		root_ = pairing_heap_merge(
		    root_, &elems_[(uint32_t)root_], i, n, elems_, cmp_);
	}

	// add a new element to the pqueue
	void
	push(search::search_node* val)
	{
		assert(!contains(val));
		auto [i, n] = new_node_(val);
		if(!root_.is_none())
		{
			n->set_child(pairing_heap_id::none());
			root_ = pairing_heap_merge(
			            root_, &elems_[(uint32_t)root_], i, n, elems_, cmp_)
			            .first;
		}
		else
		{
			root_ = i;
			n->clear();
		}
		size_ += 1;
	}

	// remove the top element from the pqueue
	search::search_node*
	pop()
	{
		if(!root_.is_none())
		{
			delete_elem_(root_);
			tree_node& root_n = elems_[(uint32_t)root_];
			if(auto rn_c = root_n.get_child(); !rn_c.is_none())
			{
				root_ = pairing_heap_merge_siblings(rn_c, elems_, cmp_).first;
			}
			else { root_ = pairing_heap_id::none(); }
			size_                   -= 1;
			search::search_node* ans = root_n.get_value();
			assert(contains(ans));
			ans->set_priority(warthog::INF32); // for contains function
			return ans;
		}
		assert(size_ == 0);
		return nullptr;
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
		return !root_.is_none() ? elems_[(uint32_t)root_].get_value()
		                        : nullptr;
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

	int
	get_heap_ops() const
	{
		return 0;
	}

	size_t
	mem()
	{
		return 0;
	}

private:
	pairing_heap_id root_ = pairing_heap_id::none();
	uint32_t size_        = 0;
	std::vector<tree_node> elems_;
	std::vector<pairing_heap_id> reuse_;
	[[no_unique_address]] Compare cmp_;

	std::pair<pairing_heap_id, tree_node*>
	new_node_(search::search_node* n)
	{
		pairing_heap_id i = new_elem_();
		tree_node& t      = elems_[(uint32_t)i];
		t.set_value(n);
		n->set_priority((uint32_t)i);
		return {i, &t};
	}
	pairing_heap_id
	new_elem_()
	{
		if(!reuse_.empty())
		{
			pairing_heap_id e = reuse_.back();
			reuse_.pop_back();
			return e;
		}
		elems_.emplace_back();
		return pairing_heap_id(elems_.size() - 1);
	}
	void
	delete_elem_(pairing_heap_id i)
	{
		reuse_.push_back(i);
	}
};

} // namespace warthog::queue

#endif // WARTHOG_QUEUE_PAIRING_QUEUE_H
