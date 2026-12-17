#ifndef WARTHOG_UTIL_PQUEUE_H
#define WARTHOG_UTIL_PQUEUE_H

/// @file pqueue.h
///
/// A min priority queue. Loosely based on an implementation from HOG
/// by Nathan Sturtevant.
///
/// @author dharabor
/// @date 09/08/2012
//

#include <warthog/queue/binary_queue.h>


namespace warthog::util
{

// Kept for backward compability reasons
template<class Comparator = std::less<search::search_node>>
using pqueue = queue::binary_queue<Comparator>;

using pqueue_min = pqueue<std::less<search::search_node>>;
using pqueue_max = pqueue<std::greater<search::search_node>>;

}

#endif // WARTHOG_UTIL_PQUEUE_H
