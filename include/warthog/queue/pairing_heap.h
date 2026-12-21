#ifndef WARTHOG_QUEUE_PAIRING_HEAP_H
#define WARTHOG_QUEUE_PAIRING_HEAP_H

/// @file pairing_heap.h
///
/// A set of functions to manipulate pairing heap.
/// Inherit pairing_heap_connection for connection, support for multiple heaps
/// using a single node can be done using multiple pairing_heap_connection
/// as member values combined with std::views::transform when passing the node.
///
/// pairing_heap_value supports a generic value and connection node, supporting
/// value and pointers (dereferenced when using operator<).
///
/// Node follow many terms, including:
/// - root node: a node that is root, with defined parent=prev=next=nullptr.
/// - floating node: a node that is a root of a subtree, but the
/// parent/prev/next are undefined.
/// - non-root node: a node that is formally set and is not root, thus
/// parent!=nullptr.
/// - regular node: any root or non-root node with all connections defined.
/// - single node: a node with no defined connections.
///
/// Connection of a paring heap follows the follow pattern:
/// :node
/// node->get_parent() => get parent of node, or nullptr for a root node
/// node->get_prev() => previous sibling, or nullptr for fist sibling
/// node->get_next() => next sibling, or nullptr for last sibling
/// node->get_child() => first child, or none for leaf node
///
/// @author Ryan Hechenberger
/// @date 2026-12-12

#include <warthog/constants.h>

#include <algorithm>
#include <cassert>
#include <concepts>
#include <expected>
#include <ranges>
#include <unordered_set>
#include <vector>

namespace warthog::queue
{

struct pairing_heap_connection;

/// @brief the id used to store connections inside a pairing heap
struct pairing_heap_id
    : warthog::identity_base<pairing_heap_connection, uint32_t>
{
	using identity_base::identity_base;
	pairing_heap_id(identity_base id) noexcept : identity_base(id) { }

	constexpr bool
	is_none() const noexcept
	{
		return static_cast<int32_t>(this->id) < 0;
	}
};
/// @brief the node connections, does not store the value
struct alignas(uint64_t) pairing_heap_connection
{
	pairing_heap_id child, parent, next, prev;

	void
	set_parent(pairing_heap_id v) noexcept
	{
		parent = v;
	}
	pairing_heap_id
	get_parent() const noexcept
	{
		return parent;
	}
	void
	set_child(pairing_heap_id v) noexcept
	{
		child = v;
	}
	pairing_heap_id
	get_child() const noexcept
	{
		return child;
	}
	void
	set_prev(pairing_heap_id v) noexcept
	{
		prev = v;
	}
	pairing_heap_id
	get_prev() const noexcept
	{
		return prev;
	}
	void
	set_next(pairing_heap_id v) noexcept
	{
		next = v;
	}
	pairing_heap_id
	get_next() const noexcept
	{
		return next;
	}

	void
	clear() noexcept
	{
		child = parent = next = prev = pairing_heap_id::none();
	}
};

/// @brief stores VT value and uses default < or > operator for VT, along with
/// pairing_heap_connection.
/// @tparam VT the value type to store, pointer specialised to dereference for
/// comparing operator.
template<typename VT>
struct pairing_heap_value : pairing_heap_connection
{
	VT value;

	void
	set_value(const VT& v) noexcept
	{
		value = v;
	}
	const VT&
	get_value() const noexcept
	{
		return value;
	}

	bool
	operator<(const pairing_heap_value& o) const noexcept(
	    noexcept(std::declval<const VT&>() < std::declval<const VT&>()))
	{
		return value < o.value;
	}
	bool
	operator>(const pairing_heap_value& o) const noexcept(
	    noexcept(std::declval<const VT&>() > std::declval<const VT&>()))
	{
		return value > o.value;
	}
};
/// @brief specialisation for V* on pairing_heap_value, dereferences for
/// operators.
/// @tparam VT the value type to store.
template<typename VT>
struct pairing_heap_value<VT*> : pairing_heap_connection
{
	VT* value;

	void
	set_value(VT* v) noexcept
	{
		assert(v != nullptr);
		value = v;
	}
	VT*
	get_value() const noexcept
	{
		return value;
	}

	bool
	operator<(const pairing_heap_value& o) const noexcept(
	    noexcept(std::declval<const VT&>() < std::declval<const VT&>()))
	    requires requires {
		    std::declval<const VT&>() < std::declval<const VT&>();
	    }
	{
		return std::as_const(*value) < std::as_const(*o.value);
	}
	bool
	operator>(const pairing_heap_value& o) const noexcept(
	    noexcept(std::declval<const VT&>() > std::declval<const VT&>()))
	    requires requires {
		    std::declval<const VT&>() > std::declval<const VT&>();
	    }
	{
		return std::as_const(*value) > std::as_const(*o.value);
	}
};

/// @brief merge 2 floating nodes and return new root
/// @param root1_i floating node 1 index
/// @param root1 floating node 1 pointer
/// @param root2_i floating node 2 index
/// @param root2 floating node 2 pointer
/// @param nodes accessor for all nodes
/// @param comp priority compare, used as comp(proj(*n1), proj(*n2))
/// @param proj convert Node* into value used in comp
/// @return new root index and pointer
/// @pre root1 == &nodes[root1_i]
/// @pre root2 == &nodes[root2_i]
template<
    typename Node, std::ranges::random_access_range R_Nodes,
    class Comp = std::less<void>, class Proj = std::identity>
std::pair<pairing_heap_id, Node*>
pairing_heap_merge(
    pairing_heap_id root1_i, Node* root1, pairing_heap_id root2_i, Node* root2,
    R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(
	    !root1_i.is_none() && root1 != nullptr
	    && root1 == &nodes[(uint32_t)root1_i]);
	assert(
	    !root2_i.is_none() && root2 != nullptr
	    && root2 == &nodes[(uint32_t)root2_i]);

	if(comp(proj(*root2), proj(*root1)))
	{
		std::swap(root1_i, root2_i);
		std::swap(root1, root2);
	}

	root1->set_parent(pairing_heap_id::none());
	root1->set_prev(pairing_heap_id::none());
	root1->set_next(pairing_heap_id::none());
	root2->set_parent(root1_i);
	root2->set_prev(pairing_heap_id::none());
	root2->set_next(pairing_heap_id::none());
	if(pairing_heap_id r1c = root1->get_child(); !r1c.is_none())
	{
		// root1 has child, appent root2
		root2->set_next(r1c);
		assert(nodes[(uint32_t)r1c].get_prev().is_none());
		nodes[(uint32_t)r1c].set_prev(root2_i);
	}
	root1->set_child(root2_i);
	return {root1_i, root1};
}
template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
auto
pairing_heap_merge(
    pairing_heap_id root1_i, pairing_heap_id root2_i, R_Nodes&& nodes,
    Comp comp = {}, Proj proj = {})
{
	return pairing_heap_merge(
	    root1_i, &nodes[(uint32_t)root1_i], root2_i, &nodes[(uint32_t)root2_i],
	    nodes, comp, proj);
}

/// @brief pops a node from the tree.
/// @param root_i the root index of the tree
/// @param root the root of the tree
/// @param nodes accessor for all nodes
/// @param comp priority compare, used as comp(proj(*n1), proj(*n2))
/// @param proj convert Node* into value used in comp
/// @return the new root index if tree is not empty
/// (!root->get_child().is_none()), otherwise pairing_heap_id::none()
/// @pre root == &nodes[root_i]
///
/// The general pop operation of the root node.
///
/// Merging strategy: !root->get_child().is_none() =>
/// pairing_heap_merge_siblings.
template<
    typename Node, std::ranges::random_access_range R_Nodes,
    class Comp = std::less<void>, class Proj = std::identity>
pairing_heap_id
pairing_heap_pop(
    pairing_heap_id root_i, Node* root, R_Nodes&& nodes, Comp comp = {},
    Proj proj = {})
{
	assert(
	    !root_i.is_none() && root != nullptr
	    && root == &nodes[(uint32_t)root_i]);
	assert(
	    root->get_parent().is_none() && root->get_prev().is_none()
	    && root->get_next().is_none());

	pairing_heap_id child = root->get_child();
	return !child.is_none()
	    ? pairing_heap_merge_siblings(child, nodes, comp, proj).first
	    : pairing_heap_id::none();
}
template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
void
pairing_heap_pop(
    pairing_heap_id root_i, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	pairing_heap_pop(root_i, &nodes[(uint32_t)root_i], nodes, comp, proj);
}

/// @brief push a node into the tree.
/// @param root_i the root index of the tree
/// @param root the root of the tree
/// @param node_i the single node index to remove
/// @param node the single node to remove
/// @param nodes accessor for all nodes
/// @param comp priority compare, used as comp(proj(*n1), proj(*n2))
/// @param proj convert Node* into value used in comp
/// @return root_i if comp(proj(*root), proj(*node)), else node_i
/// @pre root == &nodes[root_i]
/// @pre node == &nodes[node_i]
///
/// The general push operation of a single node.
/// This differs from pairing_heap_merge in that it expects root to be a root
/// node and node be a single node. This can reduce the number of operations,
/// and does not require calling node->set_child(pairing_heap_id::none()) in
/// advanced.
template<
    typename Node, std::ranges::random_access_range R_Nodes,
    class Comp = std::less<void>, class Proj = std::identity>
pairing_heap_id
pairing_heap_push(
    pairing_heap_id root_i, Node* root, pairing_heap_id node_i, Node* node,
    R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(
	    root_i.is_none()
	    || (root != nullptr && root == &nodes[(uint32_t)root_i]));
	assert(
	    !node_i.is_none() && node != nullptr
	    && node == &nodes[(uint32_t)node_i]);

	node->clear();
	if(root_i.is_none()) [[unlikely]]
	{
		// no root, make node_i root
		return node_i;
	}
	if(comp(proj(*root), proj(*node)))
	{
		// keep root as node
		pairing_heap_add_child(root_i, root, node_i, node, nodes);
		return root_i;
	}
	// node is new root
	node->set_child(root_i);
	root->set_parent(node_i);
	return node_i;
}
template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
void
pairing_heap_push(
    pairing_heap_id root_i, pairing_heap_id node_i, R_Nodes&& nodes,
    Comp comp = {}, Proj proj = {})
{
	pairing_heap_push(root_i, node_i, &nodes[(uint32_t)node_i], nodes);
}

/// @brief remove node from a tree, return a new root if node removed is root.
/// @param root_i the root index of the tree
/// @param node_i the node index to remove
/// @param node the node to remove
/// @param nodes accessor for all nodes
/// @param comp priority compare, used as comp(proj(*n1), proj(*n2))
/// @param proj convert Node* into value used in comp
/// @return new root of all sibling nodes merged into a single tree
/// @pre start == &nodes[start_i]
/// @pre start->get_prev().is_none()
/// @return root_i if node_i != root_i, otherwise the new root
///
/// Merging strategy: if node_i == root_i, then if has a child will merge all
/// children (i.e. pop root).
///   otherwise, will detach node, if has children will merge all siblings and
///   merge resulting tree with root.
template<
    typename Node, std::ranges::random_access_range R_Nodes,
    class Comp = std::less<void>, class Proj = std::identity>
pairing_heap_id
pairing_heap_erase(
    pairing_heap_id root_i, pairing_heap_id node_i, Node* node,
    R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(!root_i.is_none());
	assert(
	    !node_i.is_none() && node != nullptr
	    && node == &nodes[(uint32_t)node_i]);

	// if node is not root, detach node from tree
	if(node_i != root_i) { pairing_heap_detach(node_i, node, nodes); }
	pairing_heap_id child_i = node->get_child();
	// if node does not have children, return root (or none if node is root)
	if(child_i.is_none())
	{
		// return none() if node_i was root, thus heap is empty
		return node_i != root_i ? root_i : pairing_heap_id::none();
	}
	// merge all children nodes into single root node
	pairing_heap_id merged_i
	    = pairing_heap_merge_siblings(child_i, nodes, comp, proj).first;
	if(node_i != root_i)
	{
		// add to root
		pairing_heap_add_child(root_i, merged_i, nodes);
		return root_i;
	}
	else
	{
		// make the new root
		return merged_i;
	}
}
template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
void
pairing_heap_erase(
    pairing_heap_id root_i, pairing_heap_id node_i, R_Nodes&& nodes,
    Comp comp = {}, Proj proj = {})
{
	pairing_heap_erase(root_i, node_i, &nodes[(uint32_t)node_i], nodes);
}

/// @brief remove non-root node and all its children from heap, making this
/// node a rooted node
/// @param node_i non-root node index
/// @param node non-root node
/// @param nodes accessor for all nodes
/// @pre node == &nodes[node_i]
/// @pre !node->get_parent().is_none()
template<typename Node, std::ranges::random_access_range R_Nodes>
void
pairing_heap_detach(pairing_heap_id node_i, Node* node, R_Nodes&& nodes)
{
	// cannot detach a root node
	assert(
	    !node_i.is_none() && node != nullptr
	    && node == &nodes[(uint32_t)node_i]);
	assert(!node->get_parent().is_none());
	pairing_heap_id prev_i = node->get_prev(), next_i = node->get_next();
	if(!prev_i.is_none())
	{
		assert(nodes[(uint32_t)node->get_parent()].get_child() != node_i);
		nodes[(uint32_t)prev_i].set_next(next_i);
	}
	else
	{
		assert(nodes[(uint32_t)node->get_parent()].get_child() == node_i);
		// update parent connector
		nodes[(uint32_t)node->get_parent()].set_child(next_i);
	}
	if(!next_i.is_none()) { nodes[(uint32_t)next_i].set_prev(prev_i); }
}
template<std::ranges::random_access_range R_Nodes>
void
pairing_heap_detach(pairing_heap_id node_i, R_Nodes&& nodes)
{
	pairing_heap_detach(node_i, &nodes[(uint32_t)node_i], nodes);
}

/// @brief When node priority has increased, update its position in tree (if
/// needed)
/// @param root_i root node index of tree
/// @param node_i regular node index to increase priority
/// @param node regular node
/// @param nodes accessor for all nodes
/// @param comp priority compare, used as comp(proj(*n1), proj(*n2))
/// @param proj convert Node* into value used in comp
/// @return new root index after operation
/// @pre !root_i.is_none()
/// @pre node == &nodes[node_i]
///
/// This is only for if the priority has not changed or increased.
/// For a decrease or unknown priority change, use pairing_heap_reinsert.
///
/// Merging strategy: if node_i == root_i, already root do nothing
///   if node_i has strictly higher priority than node->get_parent() (its
///   parent), then
///    detach node from tree and merge with root.
/// otherwise do nothing.
template<
    typename Node, std::ranges::random_access_range R_Nodes,
    class Comp = std::less<void>, class Proj = std::identity>
pairing_heap_id
pairing_heap_increase_priority(
    pairing_heap_id root_i, pairing_heap_id node_i, Node* node,
    R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(!root_i.is_none());
	assert(
	    !node_i.is_none() && node != nullptr
	    && node == &nodes[(uint32_t)node_i]);
	assert(node_i == root_i || !node->get_parent().is_none());

	if(node_i == root_i
	   || !comp(proj(*node), proj(nodes[(uint32_t)node->get_parent()])))
	{
		return root_i;
	}
	pairing_heap_detach(node_i, node, nodes);
	return pairing_heap_merge(
	           root_i, &nodes[(uint32_t)root_i], node_i, node, nodes, comp,
	           proj)
	    .first;
}
template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
pairing_heap_id
pairing_heap_increase_priority(
    pairing_heap_id root_i, pairing_heap_id node_i, R_Nodes&& nodes,
    Comp comp = {}, Proj proj = {})
{
	return pairing_heap_increase_priority(
	    root_i, node_i, &nodes[(uint32_t)node_i], nodes, comp, proj);
}

/// @brief When node priority has changed, remove and insert into tree
/// @param root_i root node index of tree
/// @param node_i regular node index to increase priority
/// @param node regular node
/// @param nodes accessor for all nodes
/// @param comp priority compare, used as comp(proj(*n1), proj(*n2))
/// @param proj convert Node* into value used in comp
/// @return new root index after operation
/// @pre !root_i.is_none()
/// @pre node == &nodes[node_i]
///
/// This is a generic update to priority, use if its possible to have
/// decreased, if known to only increase use pairing_heap_increase_priority.
/// For a decrease in priority/unknown change in priority, you should use
/// paring_heap_remove then pairing_heap_merge.
///
/// Merging strategy: pairing_heap_erase => pairing_heap_push.
template<
    typename Node, std::ranges::random_access_range R_Nodes,
    class Comp = std::less<void>, class Proj = std::identity>
pairing_heap_id
pairing_heap_reinsert(
    pairing_heap_id root_i, pairing_heap_id node_i, Node* node,
    R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	assert(!root_i.is_none());
	assert(
	    !node_i.is_none() && node != nullptr
	    && node == &nodes[(uint32_t)node_i]);
	assert(node_i == root_i || !node->get_parent().is_none());

	root_i = pairing_heap_erase(root_i, node_i, node, nodes, comp, proj);
	return pairing_heap_push(
	    root_i, &nodes[(uint32_t)root_i], node_i, node, nodes, comp, proj);
}
template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
pairing_heap_id
pairing_heap_reinsert(
    pairing_heap_id root_i, pairing_heap_id node_i, R_Nodes&& nodes,
    Comp comp = {}, Proj proj = {})
{
	return pairing_heap_reinsert(
	    root_i, node_i, &nodes[(uint32_t)node_i], nodes, comp, proj);
}

/// @brief add floating node child to a child of regular node parent
/// @param parent_i regular node index
/// @param parent regular node pointer
/// @param child_i floating node index
/// @param child floating node pointer
/// @param nodes accessor for all nodes
/// @pre parent == &nodes[parent_i]
/// @pre child == &nodes[child_i]
template<typename Node, std::ranges::random_access_range R_Nodes>
void
pairing_heap_add_child(
    pairing_heap_id parent_i, Node* parent, pairing_heap_id child_i,
    Node* child, R_Nodes&& nodes)
{
	assert(
	    !parent_i.is_none() && parent != nullptr
	    && parent == &nodes[(uint32_t)parent_i]);
	assert(
	    !child_i.is_none() && child != nullptr
	    && child == &nodes[(uint32_t)child_i]);

	child->set_parent(parent_i);
	child->set_prev(pairing_heap_id::none());
	child->set_next(pairing_heap_id::none());
	if(pairing_heap_id r1c = parent->get_child(); !r1c.is_none())
	{
		// root1 has child, appent root2
		child->set_next(r1c);
		assert(nodes[(uint32_t)r1c].get_prev().is_none());
		nodes[(uint32_t)r1c].set_prev(child_i);
	}
	parent->set_child(child_i);
}
template<std::ranges::random_access_range R_Nodes>
void
pairing_heap_add_child(
    pairing_heap_id parent_i, pairing_heap_id child_i, R_Nodes&& nodes)
{
	pairing_heap_add_child(
	    parent_i, &nodes[(uint32_t)parent_i], child_i,
	    &nodes[(uint32_t)child_i], nodes);
}

/// @brief takes the first sibling
/// @param start_i first sibling index
/// @param start first sibling
/// @param nodes accessor for all nodes
/// @param comp priority compare, used as comp(proj(*n1), proj(*n2))
/// @param proj convert Node* into value used in comp
/// @return new root of all sibling nodes merged into a single tree
/// @pre start == &nodes[start_i]
/// @pre start->get_prev().is_none()
///
/// Merging strategy: merge every consecutive pair of siblings, then merge all
/// together to get a single root.
template<
    typename Node, std::ranges::random_access_range R_Nodes,
    class Comp = std::less<void>, class Proj = std::identity>
std::pair<pairing_heap_id, Node*>
pairing_heap_merge_siblings(
    pairing_heap_id start_i, Node* start, R_Nodes&& nodes, Comp comp = {},
    Proj proj = {})
{
	assert(
	    !start_i.is_none() && start != nullptr
	    && start == &nodes[(uint32_t)start_i]);

	pairing_heap_id root_i = start_i, joined_i, next_i;
	Node *root             = start, *joined;

	assert(root->get_prev().is_none());
	joined_i = root->get_next();
	if(joined_i.is_none())
	{
		// no merge occured, thus make root node an actual root
		root->set_parent(pairing_heap_id::none());
		root->set_prev(pairing_heap_id::none());
		root->set_next(pairing_heap_id::none());
		return {root_i, root};
	}
	joined = &nodes[(uint32_t)joined_i];
	next_i = joined->get_next();

	// while nodes to merge, merge
	while(true)
	{
		std::tie(root_i, root) = pairing_heap_merge(
		    root_i, root, joined_i, joined, nodes, comp, proj);

		if(next_i.is_none()) break; // done merge

		// handled next siblings pair merge
		joined_i                 = next_i;
		joined                   = &nodes[(uint32_t)next_i];
		pairing_heap_id paired_i = joined->get_next();
		if(!paired_i.is_none())
		{
			// merge with joined
			Node* paired               = &nodes[(uint32_t)paired_i];
			next_i                     = paired->get_next();
			std::tie(joined_i, joined) = pairing_heap_merge(
			    joined_i, joined, paired_i, paired, nodes, comp, proj);
		}
		else { next_i = pairing_heap_id::none(); }
	}

	return {root_i, root};
}
template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
auto
pairing_heap_merge_siblings(
    pairing_heap_id start_i, R_Nodes&& nodes, Comp comp = {}, Proj proj = {})
{
	return pairing_heap_merge_siblings(
	    start_i, &nodes[(uint32_t)start_i], nodes, comp, proj);
}

template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
std::expected<void, uint32_t>
pairing_heap_check(
    pairing_heap_id root_i, size_t size, R_Nodes&& nodes, Comp comp = {},
    Proj proj = {})
{
	if(root_i.is_none()) return {};

	std::unordered_set<uint32_t> node_seen;
	if(root_i.id >= size) return std::unexpected((uint32_t)root_i);
	auto* node_at = &nodes[(uint32_t)root_i];
	if(!node_at->get_parent().is_none() || !node_at->get_prev().is_none()
	   || !node_at->get_next().is_none())
		return std::unexpected((uint32_t)root_i);
	node_seen.insert((uint32_t)root_i);

	std::vector<pairing_heap_id> check;
	check.push_back(root_i);

	while(!check.empty())
	{
		// next level
		pairing_heap_id parent_i = check.back();
		check.pop_back();
		auto* parent            = &nodes[(uint32_t)parent_i];
		pairing_heap_id child_i = parent->get_child();
		if(child_i.is_none()) continue; // has no child
		// check child is valid first child
		if(child_i.id >= size) return std::unexpected(parent_i.id);
		auto* child = &nodes[(uint32_t)child_i];
		if(!child->get_prev().is_none())
			return std::unexpected((uint32_t)child_i);
		// loop through all children
		while(true)
		{
			if(node_seen.count((uint32_t)child_i) > 0)
				return std::unexpected((uint32_t)child_i);
			node_seen.insert((uint32_t)child_i);
			if(child->get_parent() != parent_i)
				return std::unexpected((uint32_t)child_i);
			if(comp(proj(*child), proj(*parent)))
				return std::unexpected((uint32_t)child_i);
			check.push_back(child_i); // queue next child
			pairing_heap_id next_i = child->get_next();
			if(next_i.is_none()) break;
			if(next_i.id >= size) return std::unexpected((uint32_t)child_i);
			child   = &nodes[(uint32_t)next_i];
			child_i = next_i;
		}
	}

	return {};
}

template<
    std::ranges::random_access_range R_Nodes, class Comp = std::less<void>,
    class Proj = std::identity>
bool
pairing_heap_contains(
    pairing_heap_id node_i, pairing_heap_id root_i, R_Nodes&& nodes)
{
	if(node_i.is_none() || root_i.is_none()) return false;
	std::vector<pairing_heap_id> back;
	back.push_back(root_i);
	while(!back.empty())
	{
		pairing_heap_id i = back.back();
		back.pop_back();
		if(i == node_i) return true;
		auto* n = &nodes[(uint32_t)i];
		for(pairing_heap_id j = n->get_child(); !j.is_none();
		    j                 = n->get_next())
		{
			back.push_back(j);
			n = &nodes[(uint32_t)j];
		}
	}
	return false;
}

} // namespace warthog::queue

#endif // WARTHOG_QUEUE_PAIRING_HEAP_H
