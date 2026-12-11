// Module to handle geographic coordinates (lat/long)
//
// The '*_xy' variants are meant to convert coordinates in usual `xy_graph`
// format to floats using the DIMACS ratio.
#ifndef WARTHOG_GEOMETRY_GEOGRAPHY_H
#define WARTHOG_GEOMETRY_GEOGRAPHY_H

#include <warthog/forward.h>

#include <cstdint>

namespace warthog::geometry
{

constexpr double EARTH_RADIUS    = 6371.0009;  // km
constexpr double TWO_EARTH_RADII = 12742.0018; // km

// Distance functions ordered by precision
enum class gps_distance
{
	spherical,
	great_circle,
	vincenty,
	exact,
	haversine,
	fast,
	approx,
};

/// @brief Compute distance using a Spherical Earth projected to a plane
double
spherical_distance(double lon_a, double lat_a, double lon_b, double lat_b);

/// @brief Compute the distance between two points on a sphere.
double
great_circle_distance(double lon_a, double lat_a, double lon_b, double lat_b);

/// @brief Compute the distance between two points using (a special case of)
/// the Vincenty formula.
double
vincenty_distance(double lon_a, double lat_a, double lon_b, double lat_b);

/// @brief Iterative Vincenty, accurate to .6mm
double
exact_distance(double lon_a, double lat_a, double lon_b, double lat_b);

/// @brief Haversine using sin^2
double
haversine(double lon_a, double lat_a, double lon_b, double lat_b);

/// @brief Haversine implement with sincospi
double
fast_haversine(double lon_a, double lat_a, double lon_b, double lat_b);

/// @brief Haversine approximation
double
haversine_approx(double lon_a, double lat_a, double lon_b, double lat_b);

/// @brief Compute distance type template type
template<gps_distance D>
double
great_distance(double lon_a, double lat_a, double lon_b, double lat_b)
{
	if constexpr(D == gps_distance::spherical)
	{
		return spherical_distance(lon_a, lat_a, lon_b, lat_b);
	}
	else if constexpr(D == gps_distance::great_circle)
	{
		return great_circle_distance(lon_a, lat_a, lon_b, lat_b);
	}
	else if constexpr(D == gps_distance::vincenty)
	{
		return vincenty_distance(lon_a, lat_a, lon_b, lat_b);
	}
	else if constexpr(D == gps_distance::exact)
	{
		return exact_distance(lon_a, lat_a, lon_b, lat_b);
	}
	else if constexpr(D == gps_distance::haversine)
	{
		return haversine(lon_a, lat_a, lon_b, lat_b);
	}
	else if constexpr(D == gps_distance::fast)
	{
		return fast_haversine(lon_a, lat_a, lon_b, lat_b);
	}
	else if constexpr(D == gps_distance::approx)
	{
		return haversine_approx(lon_a, lat_a, lon_b, lat_b);
	}
	else { static_assert(false); }
}

// Get the bearing from pos1 to pos2
double
get_bearing(double lon_a, double lat_a, double lon_b, double lat_b);

// Get the bearing of a location wrt North
double
true_bearing(double lon, double lat);

// Get angle between (ABC) given the lat/long of the three points
double
get_angle(
    double lon_a, double lat_a, double lon_b, double lat_b, double lon_c,
    double lat_c);

// Check whether, for three vectors rooted at the same point s, (sb) is between
// (sa) and (sc).
bool
between(
    double lon_a, double lat_a, double lon_b, double lat_b, double lon_c,
    double lat_c);

// Check whether vector (sb) is between (sa) and (sc)
bool
between(
    double lon_s, double lat_s, double lon_a, double lat_a, double lon_b,
    double lat_b, double lon_c, double lat_c);

double
get_bearing_xy(uint32_t lon_a, uint32_t lat_a, uint32_t lon_b, uint32_t lat_b);

double
true_bearing_xy(uint32_t lon, uint32_t lat);

double
get_angle_xy(
    uint32_t lon_a, uint32_t lat_a, uint32_t lon_b, uint32_t lat_b,
    uint32_t lon_c, uint32_t lat_c);

bool
between_xy(
    uint32_t lon_a, uint32_t lat_a, uint32_t lon_b, uint32_t lat_b,
    uint32_t lon_c, uint32_t lat_c);

bool
between_xy(
    uint32_t lon_s, uint32_t lat_s, uint32_t lon_a, uint32_t lat_a,
    uint32_t lon_b, uint32_t lat_b, uint32_t lon_c, uint32_t lat_c);

} // namespace warthog::geometry

#endif // WARTHOG_GEOMETRY_GEOGRAPHY_H
