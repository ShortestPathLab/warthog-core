#ifndef WARTHOG_UTIL_AVX_QUEUE_H
#define WARTHOG_UTIL_AVX_QUEUE_H

/// @file pqueue.h
///
/// A min priority queue. Loosely based on an implementation from HOG
/// by Nathan Sturtevant.
///
/// @author dharabor
/// @date 09/08/2012
//

#include <warthog/search/search_node.h>
#include <warthog/util/intrin.h>

#include <cassert>
#include <iostream>
#include <bit>
#include <limits>
#include <algorithm>

#include <cmath>

namespace warthog::util
{

template <size_t Block8_P2 = 0>
class avx_queue
{
public:
	static_assert(Block8_P2 <= 1);
	static consteval float node_null() noexcept { return std::numeric_limits<float>::max(); }
	// static consteval float root_null() noexcept { return std::numeric_limits<float>::min(); }

	static consteval size_t block8() noexcept { return 1u << Block8_P2; }
	static consteval size_t block_count() noexcept { return block8() * 8; }
	static consteval uint32_t block8_pow() noexcept { return static_cast<uint32_t>(3u + Block8_P2); }
	static consteval uint32_t block8_mask() noexcept { return ~(~0u << block8_pow()); }

	struct bucket_value
	{
		alignas(8*4) float d[block_count()];

		std::pair<float, int> argmax() const noexcept
		{
			__m256 full[block8()];
			for (size_t i = 0; i < block8(); ++i) {
				full[i] = _mm256_load_ps(+d + 8*i);
			}
			__m256 reduct;
			if constexpr (Block8_P2 == 0) {
				reduct = full[0];
			} else if constexpr (Block8_P2 == 1) {
				reduct = _mm256_max_ps(full[0],full[1]);
			}
			auto half = _mm256_movehdup_ps(reduct);
			auto max4 = _mm256_max_ps(reduct,half);
			auto max4p = _mm256_permute_ps(max4, 0b00001010);
			auto max2 = _mm256_max_ps(max4,max4p);
			auto max2ub = _mm256_extractf128_ps(max2, 1);
			auto max1 = _mm_max_ps(_mm256_castps256_ps128(max2), max2ub);
			float maxv = _mm_cvtss_f32(max1);
			auto repval = _mm256_broadcastss_ps(max1);
			// get index
			int pos;
			if constexpr (Block8_P2 == 0) {
				auto eqval = _mm256_cmp_ps(repval, full[0], _CMP_EQ_OQ);
				pos = _mm256_movemask_ps(eqval);
				[[assume(pos != 0)]];
				pos = std::countr_zero(static_cast<uint32_t>(pos));
			} else if constexpr (Block8_P2 == 1) {
				auto eqval = _mm256_cmp_ps(repval, full[0], _CMP_EQ_OQ);
				pos = _mm256_movemask_ps(eqval);
				eqval = _mm256_cmp_ps(repval, full[1], _CMP_EQ_OQ);
				int pos2 =  _mm256_movemask_ps(eqval);
				[[assume(pos != 0 || pos2 != 0)]];
				pos = pos != 0 ? std::countr_zero(static_cast<uint32_t>(pos))
					: std::countr_zero(static_cast<uint32_t>(pos2)) + 8;
			}
			assert(0 <= pos && pos < block_count());
			[[assume(0 <= pos && pos < block_count())]];
			return {maxv, pos};
		}

		std::pair<float, int> argmin() const noexcept
		{
			__m256 full[block8()];
			for (size_t i = 0; i < block8(); ++i) {
				full[i] = _mm256_load_ps(+d + 8*i);
			}
			__m256 reduct;
			if constexpr (Block8_P2 == 0) {
				reduct = full[0];
			} else if constexpr (Block8_P2 == 1) {
				reduct = _mm256_min_ps(full[0],full[1]);
			}
			auto half = _mm256_movehdup_ps(reduct);
			auto max4 = _mm256_min_ps(reduct,half);
			auto max4p = _mm256_permute_ps(max4, 0b00001010);
			auto max2 = _mm256_min_ps(max4,max4p);
			auto max2ub = _mm256_extractf128_ps(max2, 1);
			auto max1 = _mm_min_ps(_mm256_castps256_ps128(max2), max2ub);
			float maxv = _mm_cvtss_f32(max1);
			auto repval = _mm256_broadcastss_ps(max1);
			// get index
			int pos;
			if constexpr (Block8_P2 == 0) {
				auto eqval = _mm256_cmp_ps(repval, full[0], _CMP_EQ_OQ);
				pos = _mm256_movemask_ps(eqval);
				[[assume(pos != 0)]];
				pos = std::countr_zero(static_cast<uint32_t>(pos));
			} else if constexpr (Block8_P2 == 1) {
				auto eqval = _mm256_cmp_ps(repval, full[0], _CMP_EQ_OQ);
				pos = _mm256_movemask_ps(eqval);
				eqval = _mm256_cmp_ps(repval, full[1], _CMP_EQ_OQ);
				int pos2 =  _mm256_movemask_ps(eqval);
				[[assume(pos != 0 || pos2 != 0)]];
				pos = pos != 0 ? std::countr_zero(static_cast<uint32_t>(pos))
					: std::countr_zero(static_cast<uint32_t>(pos2)) + 8;
			}
			assert(0 <= pos && pos < block_count());
			[[assume(0 <= pos && pos < block_count())]];
			return {maxv, pos};
		}

		void init() noexcept
		{
			std::fill_n(d, block_count(), node_null());
		}
	};

	avx_queue(uint32_t size = 1024) : bucketsize_{(size + block8_mask()) / block8_pow()}
	{
		bucketsize_ = std::max(bucketsize_, static_cast<uint32_t>(4));
		heap_ = std::make_unique<bucket_value[]>(bucketsize_);
		elts_ = std::make_unique<search::search_node*[]>(bucketsize_ * block_count());
	}

	// removes all elements from the pqueue
	void
	clear()
	{
		queuesize_ = 0;
		queueinit_ = 0;
		heap_ops_  = 0;
	}

	// reprioritise the specified element (up or down)
	void
	decrease_key(search::search_node* val)
	{
		assert(val->get_priority() < queuesize_);
		heapify_up(val->get_priority(), static_cast<float>(val->get_f()));
	}

	void
	increase_key(search::search_node* val)
	{
		assert(val->get_priority() < queuesize_);
		heapify_down(val->get_priority(), static_cast<float>(val->get_f()));
	}

	// add a new element to the pqueue
	void
	push(search::search_node* val)
	{
		if(contains(val)) { return; }

		uint32_t index = queuesize_++;
		bucket_value* B = get_bucket(index); // must be called before setting elts_
		float value = static_cast<float>(val->get_f());
		elts_[index]       = val;
		val->set_priority(index);
		heapify_up(index, value);
	}

	// remove the top element from the pqueue
	search::search_node*
	pop()
	{
		if(queuesize_ == 0) { return nullptr; }

		auto [bucket_f,bucket_i] = heap_[0].argmin();
		heap_[0].d[bucket_i] = node_null();
		search::search_node* ans = elts_[bucket_i];
		ans->set_priority(warthog::INF32);
		queuesize_--;

		// if(queuesize_ > 0) not required to check
		elts_[bucket_i] = elts_[queuesize_];
		elts_[bucket_i]->set_priority(bucket_i);
		heapify_down(bucket_i, std::exchange(heap_[queuesize_>>block8_pow()].d[queuesize_&block8_mask()], node_null()));

		return ans;
	}

	// @return true if heap contains search node @param n
	// and return false if it does not
	inline bool
	contains(search::search_node* n)
	{
		uint32_t index = n->get_priority();
		if(index < queuesize_ && &*n == &*elts_[index]) { return true; }
		return false;
	}

	// retrieve the top element without removing it
	inline search::search_node*
	peek()
	{
		if(queuesize_ > 0) { return this->elts_[0]; }
		return 0;
	}

	uint32_t
	get_heap_ops()
	{
		return heap_ops_;
	}

	inline uint32_t
	size()
	{
		return queuesize_;
	}

	size_t
	mem()
	{
		return bucketsize_ * sizeof(search::search_node*) + sizeof(*this);
	}

	int heap_error_index() const
	{
		uint32_t buckets = (queuesize_ + block8_mask()) / block8();
		uint32_t leaf = buckets / 2;
		int last_size = queuesize_ % block_count();
		last_size = last_size != 0 ? last_size : block_count();
		for (uint32_t bucket = 0; bucket < buckets; ++bucket) {
			bucket_value& B = heap_[bucket];
			for (int i = 0; i < block_count(); ++i) {
				if (!std::isfinite(B.d[i]))
					return (int)(bucket*block_count()) + i;
				if (B.d[i] == node_null()) {
					if (bucket == buckets-1) {
						// check is at end
						if (i < (queuesize_ & block8_mask()))
							return (int)(bucket*block_count()) + i;
					} else {
						return (int)(bucket*block_count()) + i;
					}
				}
			}
			if (bucket < leaf) {
				auto me = std::max_element(+B.d, +B.d + block_count());
				float maxv = *me;
				for (int i = 1; i <= 2; ++i) {
					uint32_t child = (bucket << 1) + i;
					if (child < buckets) {
						bucket_value& C = heap_[child];
						auto ce = std::min_element(+C.d, +C.d + block_count());
						float minv = *ce;
						if (minv < maxv)
							return (int)(child * block_count() + (ce - +C.d));
					}
				}
			}
		}

		return -1;
	}

private:
	uint32_t bucketsize_ = 0;
	uint32_t queuesize_ = 0;
	uint32_t queueinit_ = 0;
	std::unique_ptr<bucket_value[]> heap_;
	std::unique_ptr<search::search_node*[]> elts_;
	uint32_t heap_ops_ = 0;

	bucket_value* get_bucket(uint32_t index)
	{
		uint32_t bucket = index >> block8_pow();
		if (index >= queueinit_) {
			assert(index == queueinit_);
			queueinit_ += block_count();
			// new bucket
			if (bucket >= bucketsize_) {
				assert(bucket == bucketsize_);
				// upsize bucket
				resize(bucketsize_ * 2);
			}
			assert(bucket < bucketsize_);
			bucket_value& v = heap_[bucket];
			v.init();
			return &v;
		}
		return &heap_[bucket];
	}

	// reorders the subpqueue containing elts_[index]
	void
	heapify_up(uint32_t index, float value)
	{
		heap_ops_++;
		assert(index < queuesize_);
		bucket_value* heap = heap_.get();
		uint32_t bucket = index >> block8_pow();
		heap[bucket].d[index&block8_mask()] = value;
		while(bucket > 0)
		{
			uint32_t parent = (bucket - 1) >> 1;
			auto [parent_f,parent_i] = heap[parent].argmax();
			if(value < parent_f)
			{
				// move up
				heap[parent].d[parent_i] = value;
				heap[bucket].d[index & block8_mask()] = parent_f;
				bucket = parent;
				parent = (parent << block8_pow()) + parent_i;
				swap_elts(parent, index);
				index = parent;
			}
			else { break; }
		}
	}

	// reorders the subpqueue under elts_[index]
	void
	heapify_down(uint32_t index, float value)
	{
		heap_ops_++;
		bucket_value* heap = heap_.get();
		uint32_t buckets = (queuesize_ + block8_mask()) >> block8_pow();
		uint32_t bucket = index >> block8_pow();
		heap[bucket].d[index&block8_mask()] = value;
		while(true)
		{
			// find smallest (or largest, depending on heap type) child
			uint32_t child1 = (bucket << 1) + 1;
			if (child1 >= buckets)
			{break;}
			uint32_t child2 = (bucket << 1) + 2;
			uint32_t which  = child1;
			auto [which_f,which_i] = heap[child1].argmin();
			if(child2 < buckets)
			{
				auto [child2_f,child2_i] = heap[child2].argmin();
				if (child2_f < which_f) {
					// child2 is smaller
					which_f = child2_f;
					which_i = child2_i;
					which = child2;
				}
			}

			// swap child with parent if necessary
			if(which_f < value)
			{
				// child is bigger, swap with smallest child
				heap[which].d[which_i] = value;
				heap[bucket].d[index & block8_mask()] = which_f;
				bucket = which;
				which = (which << block8_pow()) + which_i;
				swap_elts(which, index);
				index = which;
			}
			else { break; }
		}
	}

	// allocates more memory so the pqueue can grow
	void
	resize(uint32_t newbucket)
	{
		assert(newbucket >= 4);
		[[assume(newbucket >= 4)]];
		[[assume(bucketsize_ >= 4)]];
		if(newbucket < bucketsize_)
		{
			WARTHOG_GCRIT_FMT(
			    "pqueue::resize newsize({}) < queuesize({})", newbucket,
			    bucketsize_);
			throw std::logic_error("newsize < queuesize_");
		}


		auto new_heap = std::make_unique<bucket_value[]>(newbucket);
		std::move(heap_.get(), heap_.get() + bucketsize_, new_heap.get());
		heap_ = std::move(new_heap);
		auto new_elts = std::make_unique<search::search_node*[]>(newbucket*block_count());
		std::move(elts_.get(), elts_.get() + bucketsize_*block_count(), new_elts.get());
		elts_ = std::move(new_elts);
		bucketsize_ = newbucket;
	}

	// swap the positions of two nodes in the underlying array
	void
	swap_elts(uint32_t index1, uint32_t index2)
	{
		assert(index1 < queuesize_ && index2 < queuesize_);

		search::search_node* tmp = elts_[index1];
		elts_[index1]            = elts_[index2];
		elts_[index1]->set_priority(index1);
		elts_[index2] = tmp;
		tmp->set_priority(index2);
	}
};

}

#endif // WARTHOG_UTIL_AVX_QUEUE_H
