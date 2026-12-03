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
spherical_distance(double lat_a, double lon_a, double lat_b, double lon_b);

/// @brief Compute the distance between two points on a sphere.
double
great_circle_distance(double lat_a, double lon_a, double lat_b, double lon_b);

/// @brief Compute the distance between two points using (a special case of) the
/// Vincenty formula.
double
vincenty_distance(double lat_a, double lon_a, double lat_b, double lon_b);

/// @brief Iterative Vincenty, accurate to .6mm
double
exact_distance(double lat_a, double lon_a, double lat_b, double lon_b);

/// @brief Haversine using sin^2
double
haversine(double lat_a, double lon_a, double lat_b, double lon_b);

/// @brief Haversine implement with sincospi
double
fast_haversine(double lat_a, double lon_a, double lat_b, double lon_b);

/// @brief Haversine approximation
double
haversine_approx(double lat_a, double lon_a, double lat_b, double lon_b);

/// @brief Compute distance type template type
template <gps_distance D>
double
great_distance(double lat_a, double lon_a, double lat_b, double lon_b)
{
    if constexpr (D == gps_distance::spherical) {
        return spherical_distance(lat_a, lon_a, lat_b, lon_b);
    } else if constexpr (D == gps_distance::great_circle) {
        return great_circle_distance(lat_a, lon_a, lat_b, lon_b);
    } else if constexpr (D == gps_distance::vincenty) {
        return vincenty_distance(lat_a, lon_a, lat_b, lon_b);
    } else if constexpr (D == gps_distance::exact) {
        return exact_distance(lat_a, lon_a, lat_b, lon_b);
    } else if constexpr (D == gps_distance::haversine) {
        return haversine(lat_a, lon_a, lat_b, lon_b);
    } else if constexpr (D == gps_distance::fast) {
        return fast_haversine(lat_a, lon_a, lat_b, lon_b);
    } else if constexpr (D == gps_distance::approx) {
        return haversine_approx(lat_a, lon_a, lat_b, lon_b);
    } else {
        static_assert(false);
    }
}

// Get the bearing from pos1 to pos2
double
get_bearing(double lat_a, double lng_a, double lat_b, double lng_b);

// Get the bearing of a location wrt North
double
true_bearing(double lat, double lng);

// Get angle between (ABC) given the lat/long of the three points
double
get_angle(
    double lat_a, double lng_a, double lat_b, double lng_b, double lat_c,
    double lng_c);

// Check whether, for three vectors rooted at the same point s, (sb) is between
// (sa) and (sc).
bool
between(
    double lat_a, double lng_a, double lat_b, double lng_b, double lat_c,
    double lng_c);

// Check whether vector (sb) is between (sa) and (sc)
bool
between(
    double lat_s, double lng_s, double lat_a, double lng_a, double lat_b,
    double lng_b, double lat_c, double lng_c);

double
get_bearing_xy(uint32_t lat1, uint32_t lng1, uint32_t lat2, uint32_t lng2);

double
true_bearing_xy(uint32_t lng, uint32_t lat);

double
get_angle_xy(
    uint32_t lat_a, uint32_t lng_a, uint32_t lat_b, uint32_t lng_b,
    uint32_t lat_c, uint32_t lng_c);

bool
between_xy(
    uint32_t lat_a, uint32_t lng_a, uint32_t lat_b, uint32_t lng_b,
    uint32_t lat_c, uint32_t lng_c);

bool
between_xy(
    uint32_t lat_s, uint32_t lng_s, uint32_t lat_a, uint32_t lng_a,
    uint32_t lat_b, uint32_t lng_b, uint32_t lat_c, uint32_t lng_c);

} // namespace warthog::geometry

#endif // WARTHOG_GEOMETRY_GEOGRAPHY_H
