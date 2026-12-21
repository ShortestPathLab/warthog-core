#ifndef WARTHOG_HEURISTIC_WEIGHTED_HEURISTIC_H
#define WARTHOG_HEURISTIC_WEIGHTED_HEURISTIC_H

/// @file octile_heuristic.h
///
/// Analogue of Manhattan Heuristic but for 8C grids (cf. 4C).
///
/// @author Ryan Hechenberger
/// @date 2026-12-08

#include <warthog/constants.h>

#include "heuristic_value.h"
#include <type_traits>
#include <utility>
#include <warthog/util/helpers.h>

namespace warthog::heuristic
{

template<typename H>
class weighted_heuristic : H
{
public:
	weighted_heuristic()
	    requires(std::is_default_constructible_v<H>)
	= default;
	template<typename... Args>
	constexpr weighted_heuristic(double weight, Args&&... args)
	    : H(std::forward<Args>(args)...), hscale_(weight)
	{ }

	void
	h(heuristic_value* hv)
	{
		H::h(hv);
		hv->lb_ *= hscale_;
	}

	void
	set_hscale(double hscale)
	{
		hscale_ = hscale;
	}

	double
	get_hscale()
	{
		return hscale_;
	}

	constexpr size_t
	mem()
	{
		return sizeof(this);
	}

private:
	double hscale_ = 1.0;
};

} // namespace warthog::heuristic

#endif // WARTHOG_HEURISTIC_WEIGHTED_HEURISTIC_H
