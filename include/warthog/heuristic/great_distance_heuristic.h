#ifndef WARTHOG_HEURISTIC_GREAT_DISTANCE_HEURISTIC_H
#define WARTHOG_HEURISTIC_GREAT_DISTANCE_HEURISTIC_H

/// @file great_distance_heuristic.h
///
/// Great distance as seen in geometry/geography.h.
///
/// @author Ryan Hechenberger
/// @date 2026-12-03

#include <warthog/constants.h>

#include "heuristic_value.h"
#include <warthog/domain/grid.h>
#include <warthog/geometry/geography.h>
#include <warthog/util/template.h>

#include <cmath>
#include <concepts>
#include <span>
#include <tuple>

namespace warthog::heuristic
{

template<typename BaseGet = void>
struct dimacs_to_latlon : BaseGet
{
	using BaseGet::BaseGet;

	constexpr auto
	operator()(const auto& c) const noexcept
	{
		auto c2 = BaseGet::operator()(c);
		using std::get;
		return std::tuple(
		    get<0>(c2) * warthog::DIMACS_RATIO_INV,
		    get<1>(c2) * warthog::DIMACS_RATIO_INV);
	}
};
template<>
struct dimacs_to_latlon<void>
{
	constexpr auto
	operator()(const auto& c) const noexcept
	{
		using std::get;
		return std::tuple(
		    get<0>(c) * warthog::DIMACS_RATIO_INV,
		    get<1>(c) * warthog::DIMACS_RATIO_INV);
	}
};

template<
    geometry::gps_distance D,
    typename CoordArray = std::span<const grid::spoint32>,
    typename GetXY      = dimacs_to_latlon<>>
class great_distance_heuristic
{
public:
	constexpr great_distance_heuristic(auto&& crd, GetXY&& xy = GetXY())
	    : coords_(std::move(crd)), getxy_(std::move(xy))
	{ }

	double
	h(double lat, double lon, double lat2, double lon2)
	{
		return geometry::great_distance<D>(lat, lon, lat2, lon2);
	}

	double
	h(sn_id_t id, sn_id_t id2)
	{
		auto [x, y]   = getxy_(this->coords_[id]);
		auto [x2, y2] = getxy_(this->coords_[id2]);
		return this->h(x, y, x2, y2);
	}

	void
	h(heuristic_value* hv)
	{
		hv->lb_ = h(hv->from_, hv->to_);
	}

	constexpr size_t
	mem()
	{
		return sizeof(this);
	}

private:
	CoordArray coords_;
	GetXY getxy_;
};

} // namespace warthog::heuristic

#endif // WARTHOG_HEURISTIC_GREAT_DISTANCE_HEURISTIC_H
