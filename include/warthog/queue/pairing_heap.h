#ifndef WARTHOG_UTIL_PAIRING_HEAP_H
#define WARTHOG_UTIL_PAIRING_HEAP_H

/// @file pqueue.h
///
/// A min priority queue. Loosely based on an implementation from HOG
/// by Nathan Sturtevant.
///
/// @author Ryan Hechenberger
/// @date 2026-12-12

#include <warthog/constants.h>

#include <cassert>
#include <algorithm>
#include <concepts>
#include <ranges>
#include <unordered_set>
#include <vector>
#include <expected>

namespace warthog::util
{

struct pairing_heap_connection;

struct pairing_heap_id : warthog::identity_base<pairing_heap_connection, uint32_t>
{
	using identity_base::identity_base;
	pairing_heap_id(identity_base id) noexcept
		: identity_base(id)
	{ }

	constexpr bool
	is_none() const noexcept
	{
		return static_cast<int32_t>(this->id) < 0;
	}
};
struct alignas(uint64_t) pairing_heap_connection
{
	pairing_heap_id child, parent, next, prev;

	void set_parent(pairing_heap_id v) noexcept { parent = v; }
	pairing_heap_id get_parent() const noexcept { return parent; }
	void set_child(pairing_heap_id v) noexcept { child = v; }
	pairing_heap_id get_child() const noexcept { return child; }
	void set_prev(pairing_heap_id v) noexcept { prev = v; }
	pairing_heap_id get_prev() const noexcept { return prev; }
	void set_next(pairing_heap_id v) noexcept { next = v; }
	pairing_heap_id get_next() const noexcept { return next; }

	void clear() noexcept
	{
		child = parent = next = prev = pairing_heap_id::none();
	}
};

template <typename VT>
struct pairing_heap_value : pairing_heap_connection
{
	VT value;

	void set_value(const VT& v) noexcept { value = v; }
	const VT& get_value() const noexcept { return value; }

	bool operator<(const pairing_heap_value& o) const noexcept(noexcept(std::declval<const VT&>() < std::declval<const VT&>()))
	{
		return value < o.value;
	}
	bool operator>(const pairing_heap_value& o) const noexcept(noexcept(std::declval<const VT&>() > std::declval<const VT&>()))
	{
		return value > o.value;
	}
};
template <typename VT>
struct pairing_heap_value<VT*> : pairing_heap_connection
{
	VT* value;

	void set_value(VT* v) noexcept { assert(v != nullptr); value = v; }
	VT* get_value() const noexcept { return value; }

	bool operator<(const pairing_heap_value& o) const noexcept(noexcept(std::declval<const VT&>() < std::declval<const VT&>()))
		requires requires{std::declval<const VT&>() < std::declval<const VT&>(); }
	{
		return std::as_const(*value) < std::as_const(*o.value);
	}
	bool operator>(const pairing_heap_value& o) const noexcept(noexcept(std::declval<const VT&>() > std::declval<const VT&>()))
		requires requires{std::declval<const VT&>() > std::declval<const VT&>(); }
	{
		return std::as_const(*value) > std::as_const(*o.value);
	}
};

template <typename Node, std::ranges::random_access_range R_Nodes, class Comp = std::less<void>, class Proj = std::identity>
std::pair<pairing_heap_id,Node*> pairing_heap_merge(pairing_heap_id root1_i, Node* root1, pairing_heap_id root2_i, Node* root2, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(!root1_i.is_none() && root1 != nullptr && root1 == &nodes[(uint32_t)root1_i]);
	assert(!root2_i.is_none() && root2 != nullptr && root2 == &nodes[(uint32_t)root2_i]);

	if (comp(proj(*root2), proj(*root1))) {
		std::swap(root1_i, root2_i);
		std::swap(root1, root2);
	}

	root1->set_parent(pairing_heap_id::none());
	root1->set_prev(pairing_heap_id::none());
	root1->set_next(pairing_heap_id::none());
	root2->set_parent(root1_i);
	root2->set_prev(pairing_heap_id::none());
	root2->set_next(pairing_heap_id::none());
	if (pairing_heap_id r1c = root1->get_child(); !r1c.is_none()) {
		// root1 has child, appent root2
		root2->set_next(r1c);
		assert(nodes[(uint32_t)r1c].get_prev().is_none());
		nodes[(uint32_t)r1c].set_prev(root2_i);
	}
	root1->set_child(root2_i);
	return {root1_i, root1};
}
template <std::ranges::random_access_range R_Nodes, class Comp = std::less<void>, class Proj = std::identity>
auto pairing_heap_merge(pairing_heap_id root1_i, pairing_heap_id root2_i, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	return pairing_heap_merge(root1_i, &nodes[(uint32_t)root1_i], root2_i, &nodes[(uint32_t)root2_i], nodes, comp, proj);
}

template <typename Node, std::ranges::random_access_range R_Nodes>
void pairing_heap_add_child(pairing_heap_id parent_i, Node* parent, pairing_heap_id child_i, Node* child, R_Nodes&& nodes)
{
	assert(!parent_i.is_none() && parent != nullptr && parent == &nodes[(uint32_t)parent_i]);
	assert(!child_i.is_none() && child != nullptr && child == &nodes[(uint32_t)child_i]);

	child->set_parent(parent_i);
	child->set_prev(pairing_heap_id::none());
	child->set_next(pairing_heap_id::none());
	if (pairing_heap_id r1c = parent->get_child(); !r1c.is_none()) {
		// root1 has child, appent root2
		child->set_next(r1c);
		assert(nodes[(uint32_t)r1c].get_prev().is_none());
		nodes[(uint32_t)r1c].set_prev(child_i);
	}
	parent->set_child(child_i);
}
template <std::ranges::random_access_range R_Nodes>
void pairing_heap_add_child(pairing_heap_id parent_i, pairing_heap_id child_i, R_Nodes&& nodes)
{
	pairing_heap_add_child(parent_i, &nodes[(uint32_t)parent_i], child_i, &nodes[(uint32_t)child_i], nodes);
}

template <typename Node, std::ranges::random_access_range R_Nodes>
void pairing_heap_detach(pairing_heap_id node_i, Node* node, R_Nodes&& nodes)
{
	// cannot detach a root node
	assert(!node_i.is_none() && node != nullptr && node == &nodes[(uint32_t)node_i]);
	assert(!node->get_parent().is_none());
	pairing_heap_id prev_i = node->get_prev(), next_i = node->get_next();
	if (!prev_i.is_none()) {
		assert(nodes[(uint32_t)node->get_parent()].get_child() != node_i);
		nodes[(uint32_t)prev_i].set_next(next_i);
	} else {
		assert(nodes[(uint32_t)node->get_parent()].get_child() == node_i);
		// update parent connector
		nodes[(uint32_t)node->get_parent()].set_child(next_i);
	}
	if (!next_i.is_none()) {
		nodes[(uint32_t)next_i].set_prev(prev_i);
	}
}
template <std::ranges::random_access_range R_Nodes>
void pairing_heap_detach(pairing_heap_id node_i, R_Nodes&& nodes)
{
	pairing_heap_detach(node_i, nodes[(uint32_t)node_i], nodes);
}

template <typename Node, std::ranges::random_access_range R_Nodes, class Comp = std::less<void>, class Proj = std::identity>
std::pair<pairing_heap_id,Node*> pairing_heap_merge_siblings(pairing_heap_id start_i, Node* start, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(!start_i.is_none() && start != nullptr && start == &nodes[(uint32_t)start_i]);

	pairing_heap_id root_i = start_i, joined_i, next_i;
	Node* root = start, *joined;

	assert(root->get_prev().is_none());
	joined_i = root->get_next();
	if (joined_i.is_none()) {
		// no merge occured, thus make root node an actual root
		root->set_parent(pairing_heap_id::none());
		root->set_prev(pairing_heap_id::none());
		root->set_next(pairing_heap_id::none());
		return {root_i, root};
	}
	joined = &nodes[(uint32_t)joined_i];
	next_i = joined->get_next();

	// while nodes to merge, merge
	while (true) {
		std::tie(root_i, root) = pairing_heap_merge(root_i, root, joined_i, joined, nodes, comp, proj);

		if (next_i.is_none())
			break; // done merge
		
		// handled next siblings pair merge
		joined_i = next_i;
		joined = &nodes[(uint32_t)next_i];
		pairing_heap_id paired_i = joined->get_next();
		if (!paired_i.is_none()) {
			// merge with joined
			Node* paired = &nodes[(uint32_t)paired_i];
			next_i = paired->get_next();
			std::tie(joined_i, joined) = pairing_heap_merge(joined_i, joined, paired_i, paired, nodes, comp, proj);
		} else {
			next_i = pairing_heap_id::none();
		}
	}

	return {root_i, root};
}
template <std::ranges::random_access_range R_Nodes, class Comp = std::less<void>, class Proj = std::identity>
auto pairing_heap_merge_siblings(pairing_heap_id start_i, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	return pairing_heap_merge_siblings(start_i, &nodes[(uint32_t)start_i], nodes, comp, proj);
}

template <typename Node, std::ranges::random_access_range R_Nodes, class Comp = std::less<void>, class Proj = std::identity>
pairing_heap_id pairing_heap_remove(pairing_heap_id root_i, pairing_heap_id node_i, Node* node, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(!root_i.is_none());
	assert(!node_i.is_none() && node != nullptr && node == &nodes[(uint32_t)node_i]);

	if (node_i != root_i) {
		pairing_heap_detach(node_i, node, nodes);
	}
	// merge children
	pairing_heap_id child_i = node->get_child();
	if (child_i.is_none()) {
		// return none() if node_i was root, thus heap is empty
		return node_i != root_i ? root_i : pairing_heap_id::none();
	}
	pairing_heap_id merged_i = pairing_heap_merge_siblings(child_i, nodes, comp, proj).first;
	if (node_i != root_i) {
		// add to root
		pairing_heap_add_child(root_i, merged_i, nodes);
		return root_i;
	} else {
		// make the new root
		return merged_i;
	}
}
template <std::ranges::random_access_range R_Nodes>
void pairing_heap_remove(pairing_heap_id root_i, pairing_heap_id node_i, R_Nodes&& nodes)
{
	pairing_heap_remove(root_i, node_i, &nodes[(uint32_t)node_i], nodes);
}


template <std::ranges::random_access_range R_Nodes, class Comp = std::less<void>, class Proj = std::identity>
std::expected<void,uint32_t> pairing_heap_check(pairing_heap_id root_i, size_t size, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	if (root_i.is_none())
		return {};
	
	std::unordered_set<uint32_t> node_seen;
	if (root_i.id >= size)
		return std::unexpected((uint32_t)root_i);
	auto* node_at = &nodes[(uint32_t)root_i];
	if (!node_at->get_parent().is_none() || !node_at->get_prev().is_none() || !node_at->get_next().is_none())
		return std::unexpected((uint32_t)root_i);
	node_seen.insert((uint32_t)root_i);

	std::vector<pairing_heap_id> check;
	check.push_back(root_i);
	
	while (!check.empty()) {
		// next level
		pairing_heap_id parent_i = check.back();
		check.pop_back();
		auto* parent = &nodes[(uint32_t)parent_i];
		pairing_heap_id child_i = parent->get_child();
		if (child_i.is_none())
			continue; // has no child
		// check child is valid first child
		if (child_i.id >= size)
			return std::unexpected(parent_i.id);
		auto* child = &nodes[(uint32_t)child_i];
		if (!child->get_prev().is_none())
			return std::unexpected((uint32_t)child_i);
		// loop through all children
		while (true) {
			if (node_seen.count((uint32_t)child_i) > 0)
				return std::unexpected((uint32_t)child_i);
			node_seen.insert((uint32_t)child_i);
			if (child->get_parent() != parent_i)
				return std::unexpected((uint32_t)child_i);
			if (comp(proj(*child), proj(*parent)))
				return std::unexpected((uint32_t)child_i);
			check.push_back(child_i); // queue next child
			pairing_heap_id next_i = child->get_next();
			if (next_i.is_none())
				break;
			if (next_i.id >= size)
				return std::unexpected((uint32_t)child_i);
			child = &nodes[(uint32_t)next_i];
			child_i = next_i;
		}
	}
	
	return {};
}

template <std::ranges::random_access_range R_Nodes, class Comp = std::less<void>, class Proj = std::identity>
bool pairing_heap_contains(pairing_heap_id node_i, pairing_heap_id root_i, R_Nodes&& nodes)
{
	if (node_i.is_none() || root_i.is_none())
		return false;
	std::vector<pairing_heap_id> back;
	back.push_back(root_i);
	while (!back.empty()) {
		pairing_heap_id i = back.back();
		back.pop_back();
		if (i == node_i)
			return true;
		auto* n = &nodes[(uint32_t)i];
		for (pairing_heap_id j = n->get_child(); !j.is_none(); j = n->get_next()) {
			back.push_back(j);
			n = &nodes[(uint32_t)j];
		}
	}
	return false;
}

}

#endif // WARTHOG_UTIL_PAIRING_HEAP_H
