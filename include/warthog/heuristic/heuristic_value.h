#ifndef WARTHOG_HEURISTIC_HEURISTIC_VALUE_H
#define WARTHOG_HEURISTIC_HEURISTIC_VALUE_H

/// @file heuristic_value.h
///
/// A container for passing data to and from heuristic functions.
///
/// @author dharabor
/// @date 2021-10-13

#include <warthog/constants.h>

#include <vector>

namespace warthog::heuristic
{

struct heuristic_value
{

	constexpr heuristic_value() = default;

	heuristic_value(
	    pack_id from, pack_id to, std::vector<pack_id>* ub_path = nullptr)
	{
		this->operator()(sn_id_t{from}, sn_id_t{to}, ub_path);
	}
	heuristic_value(
	    pad_id from, pad_id to, std::vector<pack_id>* ub_path = nullptr)
	{
		this->operator()(sn_id_t{from}, sn_id_t{to}, ub_path);
	}
	heuristic_value(
	    sn_id_t from, sn_id_t to, std::vector<pack_id>* ub_path = nullptr)
	{
		this->operator()(from, to, ub_path);
	}

	void
	operator()(
	    sn_id_t from, sn_id_t to, std::vector<pack_id>* ub_path = nullptr)
	{
		from_     = from;
		to_       = to;
		lb_       = warthog::COST_MAX;
		ub_       = warthog::COST_MAX;
		feasible_ = false;
		ub_path_  = ub_path;
	}

	// lower and upperbound estimates
	cost_t lb_ = warthog::COST_MAX;
	cost_t ub_ = warthog::COST_MAX;

	// the pair of states the bounds refer to
	sn_id_t from_ = warthog::SN_ID_MAX;
	sn_id_t to_   = warthog::SN_ID_MAX;

	// are the bounds abstract estimates or
	// actually feasible plans?
	bool feasible_ = false;

	// the container where the upperbound path
	// (if any) can be stored
	std::vector<pack_id>* ub_path_ = nullptr;
};

template<typename H = void>
struct heuristic_function_wrapper
{
	H* heuristic = nullptr;

	heuristic_function_wrapper() = default;
	heuristic_function_wrapper(H* l_heuristic) : heuristic(l_heuristic) { }
	heuristic_function_wrapper(const heuristic_function_wrapper&) = default;

	static void
	get_h(void* heu_inst, heuristic_value* hv)
	{
		assert(heu_inst != nullptr);
		static_cast<H*>(heu_inst)->h(hv);
	}

	void
	h(heuristic_value* hv)
	{
		assert(heuristic != nullptr);
		heuristic->h(hv);
	}

	heuristic_function_wrapper&
	operator=(H& l_heuristic)
	{
		heuristic = &l_heuristic;
		return *this;
	}

	operator bool() const noexcept { return heuristic != nullptr; }

	size_t
	mem() const noexcept
	{
		return heuristic->mem();
	}
};

template<>
struct heuristic_function_wrapper<void>
{
	using h_func         = void(void*, heuristic_value*);
	h_func* heu_function = nullptr;
	void* heuristic      = nullptr;

	heuristic_function_wrapper()                                  = default;
	heuristic_function_wrapper(const heuristic_function_wrapper&) = default;
	template<typename H>
	explicit heuristic_function_wrapper(
	    heuristic_function_wrapper<H> typed_wrapper)
	    : heu_function(&heuristic_function_wrapper<H>::get_h),
	      heuristic(typed_wrapper.heuristic)
	{ }

	void
	h(heuristic_value* hv)
	{
		assert(heu_function != nullptr);
		(*heu_function)(heuristic, hv);
	}

	template<typename H>
	heuristic_function_wrapper&
	operator=(heuristic_function_wrapper<H> typed_wrapper)
	{
		(*this) = heuristic_function_wrapper(typed_wrapper);
		return *this;
	}

	operator bool() const noexcept { return heu_function != nullptr; }

	/// @brief no way to easily return mem without including extra pointer, so
	/// return 0
	size_t
	mem() const noexcept
	{
		return 0;
	}
};

using generic_heuristic_function_wrapper = heuristic_function_wrapper<void>;

} // namespace warthog::heuristic

#endif // WARTHOG_HEURISTIC_HEURISTIC_VALUE_H
