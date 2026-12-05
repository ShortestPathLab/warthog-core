#ifndef WARTHOG_UTIL_FAST_BQUEUE_H
#define WARTHOG_UTIL_FAST_BQUEUE_H

/// @file pqueue.h
///
/// A min priority queue. Loosely based on an implementation from HOG
/// by Nathan Sturtevant.
///
/// @author Ryan Hechenberger
/// @date 2026-12-04

#include <warthog/search/search_node.h>

#include <cassert>
#include <vector>
#include <algorithm>

namespace warthog::util
{

class quick_bqueue
{
public:

	struct tree_node
	{
		search::search_node* n;
		uint32_t parent, child;
		uint32_t left, right;
	};

	quick_bqueue(unsigned int size = 1024)
	{
		elems_.reserve(size);
	}

	// removes all elements from the pqueue
	void
	clear()
	{
		queue_.clear();
		elems_.clear();
		reuse_.clear();
	}

	// reprioritise the specified element (up or down)
	void
	decrease_key(search::search_node* val)
	{
		push(val);
	}

	void
	increase_key(search::search_node*)
	{
		throw std::logic_error("quick_bqueue::increase_key not supported");
	}

	// add a new element to the pqueue
	void
	push(search::search_node* val)
	{
		uint32_t i = new_elem_();
		elems_[i] = queue_node{val->get_f(),
			val->get_g(),
			val};
		queue_.push_back(i);
		std::push_heap(queue_.begin(), queue_.end(), queue_order{elems_.data()});
	}

	// remove the top element from the pqueue
	search::search_node*
	pop()
	{
		pop_stale_();
		if (queue_.empty()) [[unlikely]] {
			return nullptr;
		}
		uint32_t e = pop_();
		search::search_node* ans = elems_[e].n;
		return ans;
	}

	// @return true if heap contains search node @param n
	// and return false if it does not
	bool
	contains(search::search_node*)
	{
		return true;
		//throw std::logic_error("quick_bqueue::contains not supported");
	}

	// retrieve the top element without removing it
	search::search_node*
	peek()
	{
		pop_stale_();
		if (!queue_.empty()) return elems_[queue_.front()].n;
		return nullptr;
	}

	uint32_t
	size() const
	{
		return queue_.size();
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
		return sizeof(queue_node) * elems_.capacity();
	}

private:
	std::vector<uint32_t> queue_;
	std::vector<queue_node> elems_;
	std::vector<uint32_t> reuse_;

	uint32_t new_elem_()
	{
		if (!reuse_.empty()) {
			uint32_t e = reuse_.back();
			reuse_.pop_back();
			return e;
		}
		elems_.emplace_back();
		return (uint32_t)(elems_.size() - 1);
	}
	void delete_elem_(uint32_t i)
	{
		reuse_.push_back(i);
	}

	int merge_roots(std::array<tree_node*, 2> nodes, std::array<uint32_t, 2> i)
	{
		int order = static_cast<int>(*nodes[0]->n < *nodes[1]->n);
		nodes[order]->parent = 0;
		add_child(nodes[order]->child, nodes[order^1], i[order], i[order^1]);
	}

	void add_child(uint32_t& parent_con, tree_node* child, uint32_t parent_i, uint32_t child_i)
	{
		child->left = 0;
		child->right = 0;
		child->parent = parent_i;
		if (parent_con) {
			// existing child, make sibling
			child->right = parent_con;
			assert(elems_[parent_con].left == 0);
			elems_[parent_con].left = child_i;
		}
		parent_con = child_i;
	}

	void detach_subtree(tree_node* node)
	{
		assert(node->parent != 0);
		// cannot detach a root node
		uint32_t left_i = node->left, right_i = node->right;
		if (left_i != 0) {
			elems_[left_i].right = right_i;
		} else {
			// update parent connector
			elems_[node->parent].child = right_i;
		}
		if (right_i != 0) {
			elems_[right_i].left = left_i;
		}
	}

	void merge_siblings(tree_node* start, uint32_t start_i)
	{
		assert(start->left != 0);
		// requires there to be siblings
		
	}
};

}

#endif // WARTHOG_UTIL_PQUEUE_H
