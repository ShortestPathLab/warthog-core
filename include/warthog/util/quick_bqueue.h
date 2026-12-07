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
		elems_.emplace_back();
	}

	// removes all elements from the pqueue
	void
	clear()
	{
		root_ = 0;
		size_ = 0;
		elems_.clear();
		elems_.emplace_back(); // use up id 0
		reuse_.clear();
	}

	// reprioritise the specified element (up or down)
	void
	decrease_key(search::search_node* val)
	{
		assert(contains(val));
		uint32_t i = static_cast<uint32_t>(val->get_priority());
		tree_node& n = elems_[i];
		if (n.parent && *n.n < *elems_[n.parent].n) {
			// detach and merge with root
			detach_subtree(&n);
			tree_node* root = (elems_.data() + root_);
			merge_rooted(root, &n, root_, i);
		}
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
		assert(!contains(val));
		auto [n,i] = new_node_(val);
		n->child = 0;
		if (root_) {
			tree_node* root_n = (elems_.data() + root_);
			merge_rooted(root_n, n, root_, i);
		} else {
			add_rooted(root_, n, 0, i);
		}
		size_ += 1;
	}

	// remove the top element from the pqueue
	search::search_node*
	pop()
	{
		if (root_) {
			delete_elem_(root_);
			tree_node* root_n = (elems_.data() + root_);
			root_ = merge_siblings(root_n->child);
			size_ -= 1;
			search::search_node* ans = root_n->n;
			assert(contains(ans));
			ans->set_priority(warthog::INF32); // for contains function
			return root_n->n;
		}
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
		return root_ ? elems_[root_].n : nullptr;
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

private:
	uint32_t root_ = 0;
	uint32_t size_ = 0;
	std::vector<tree_node> elems_;
	std::vector<uint32_t> reuse_;

	std::pair<tree_node*, uint32_t> new_node_(search::search_node* n)
	{
		uint32_t i = new_elem_();
		tree_node& t = elems_[i];
		t.n = n;
		n->set_priority(i);
		return {&t, i};
	}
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

	void merge_rooted(tree_node*& root1, tree_node* root2, uint32_t& root1_i, uint32_t root2_i)
	{
		if (*root2->n < *root1->n) {
			using std::swap;
			swap(root1, root2);
			swap(root1_i, root2_i);
		}
		root1->parent = root1->left = root1->right = 0;
		add_rooted(root1->child, root2, root1_i, root2_i);
	}

	void add_rooted(uint32_t& parent_con, tree_node* child, uint32_t parent_i, uint32_t child_i)
	{
		child->left = child->right = 0;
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
		if (left_i) {
			elems_[left_i].right = right_i;
		} else {
			// update parent connector
			elems_[node->parent].child = right_i;
		}
		if (right_i) {
			elems_[right_i].left = left_i;
		}
	}

	uint32_t merge_siblings(uint32_t start_i)
	{
		if (!start_i)
			return 0;

		uint32_t root_i = start_i, joined_i, next_i;
		tree_node* root = (elems_.data() + root_i), *joined;

		joined_i = root->right;
		if (!joined_i) {
			// no merge occured, thus make root node an actual root
			root->left = root->right = root->parent = 0;
			return root_i;
		}
		joined = (elems_.data() + joined_i);
		next_i = joined->right;

		// while nodes to merge, merge
		while (true) {
			merge_rooted(root, joined, root_i, joined_i);

			if (!next_i)
				break; // done merge
			
			// handled next siblings pair merge
			joined_i = next_i;
			joined = (elems_.data() + joined_i);
			int paired_i = joined->right;
			if (paired_i) {
				// merge with joined
				tree_node* paired = (elems_.data() + paired_i);
				next_i = paired->right;
				merge_rooted(joined, paired, joined_i, paired_i);
			} else {
				next_i = 0;
			}
		}

		return root_i;
	}
};


class pairing_queue_ptr
{
public:
	static constexpr uint32_t block_size = 1024;

	struct tree_node
	{
		search::search_node* n;
		tree_node *parent, *child;
		tree_node *left, *right;
	};

	pairing_queue_ptr(unsigned int size = 1024)
	{
		uint32_t blocks = (size + block_size - 1) / block_size;
		elems_.resize(blocks);
		for (auto& e : elems_) {
			e = std::make_unique<tree_node[]>(block_size);
		}
	}

	// removes all elements from the pqueue
	void
	clear()
	{
		root_ = nullptr;
		size_ = 0;
		block_at_ = 0;
		elem_at_ = 0;
		reuse_.clear();
	}

	// reprioritise the specified element (up or down)
	void
	decrease_key(search::search_node* val)
	{
		assert(contains(val));
		uint32_t i = static_cast<uint32_t>(val->get_priority());
		tree_node* n = node_index_(i);
		if (n->parent && *n->n < *n->parent->n) {
			// detach and merge with root
			detach_subtree(n);
			merge_rooted(root_, n);
		}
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
		assert(!contains(val));
		tree_node* n = new_node_(val);
		n->child = nullptr;
		if (root_) {
			merge_rooted(root_, n);
		} else {
			n->left = n->right = n->parent = nullptr;
			root_ = n;
		}
		size_ += 1;
	}

	// remove the top element from the pqueue
	search::search_node*
	pop()
	{
		if (root_) {
			tree_node* root = root_;
			search::search_node* ans = root->n;
			assert(contains(ans));
			uint32_t i = ans->get_priority();
			ans->set_priority(warthog::INF32);
			root_ = merge_siblings(root->child);
			delete_elem_(i);
			size_ -= 1;
			return ans;
		}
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
		return root_ ? root_->n : nullptr;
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

private:
	tree_node* root_ = nullptr;
	uint32_t block_at_ = 0;
	uint32_t elem_at_ = 0;
	uint32_t size_ = 0;
	std::vector<std::unique_ptr<tree_node[]>> elems_;
	std::vector<uint32_t> reuse_; // forword linked list

	tree_node* node_index_(uint32_t i)
	{
		assert(i < elems_.size() * block_size);
		return &elems_[i / block_size][i % block_size];
	}
	tree_node* new_node_(search::search_node* n)
	{
		auto [t,i] = new_elem_();
		n->set_priority(i);
		t->n = n;
		return t;
	}
	std::pair<tree_node*, uint32_t> new_elem_()
	{
		std::pair<tree_node*, uint32_t> ans;
		if (!reuse_.empty()) {
			// update
			ans.second = reuse_.back();
			reuse_.pop_back();
			ans.first = node_index_(ans.second);
		} else {
			ans.second = block_at_ * block_size + elem_at_;
			assert(elem_at_ <= block_size);
			[[assume(elem_at_ <= block_size)]];
			if (elem_at_ == block_size) {
				// next block
				block_at_ += 1;
				assert(block_at_ <= elems_.size());
				[[assume(block_at_ <= elems_.size())]];
				if (block_at_ == elems_.size()) {
					// new block
					elems_.emplace_back(std::make_unique<tree_node[]>(block_size));
				}
				elem_at_ = 0;
			}
			ans.first = &elems_[block_at_][elem_at_++];
		}
		return ans;
	}
	void delete_elem_(uint32_t i)
	{
		assert(i < elems_.size() * block_size);
		reuse_.push_back(i);
	}

	void merge_rooted(tree_node*& root1, tree_node* root2)
	{
		assert(root1 != nullptr && root2 != nullptr);
		if (*root2->n < *root1->n) {
			using std::swap;
			swap(root1, root2);
		}
		root1->parent = root1->left = root1->right = nullptr;
		add_rooted(root1, root2);
	}

	void add_rooted(tree_node* parent, tree_node* child)
	{
		assert(parent != nullptr && child != nullptr);
		child->left = child->right = nullptr;
		child->parent = parent;
		if (tree_node* c = parent->child; c != nullptr) {
			// existing child, make sibling
			child->right = c;
			assert(c->left == 0);
			c->left = child;
		}
		parent->child = child;
	}

	void detach_subtree(tree_node* node)
	{
		assert(node->parent != 0);
		// cannot detach a root node
		tree_node* left = node->left, *right = node->right;
		if (left) {
			left->right = right;
		} else {
			// update parent connector
			node->parent->child = right;
		}
		if (right) {
			right->left = left;
		}
	}

	tree_node* merge_siblings(tree_node* start)
	{
		if (!start)
			return 0;

		tree_node* root = start, *joined, *next;

		joined = root->right;
		if (!joined) {
			// no merge occured, thus make root node an actual root
			root->left = root->right = root->parent = 0;
			return root;
		}
		next = joined->right;

		// while nodes to merge, merge
		while (true) {
			merge_rooted(root, joined);

			if (!next)
				break; // done merge
			
			// handled next siblings pair merge
			joined = next;
			tree_node* paired = joined->right;
			if (paired) {
				// merge with joined
				next = paired->right;
				merge_rooted(joined, paired);
			} else {
				next = nullptr;
			}
		}

		return root;
	}
};

}

#endif // WARTHOG_UTIL_PQUEUE_H
