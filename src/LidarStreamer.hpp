#pragma once
#ifndef LIDARSTREAMERBASE_HPP
#define LIDARSTREAMERBASE_HPP

#include"algos_pch.hpp"

namespace lapis {
    class LidarStreamer {
    public:
        virtual ~LidarStreamer() = default;

        //The span returned is only guaranteed to be valid until getPoints is called again.
        //The number of points returned may be less than n, but is guaranteed to never be greater.
        //0 points may be returned even if the stream is not yet exhausted. Use hasMorePoints(), not getPoints(n).size() to determine if the stream is exhausted.
        //If n > 0, this function will always advance the stream (unless it's exhausted)
        //The memory allocation may scale with n, rather than with the actual number of points returned
        //The returned span may be invalidated by calling getPoints again, calling reset(), or the destruction of the LidarStreamer.
        //This function is not guaranteed to be thread-safe
        //getPoints(nPoints()) is guaranteed to return all valid points and exhaust the stream
        virtual const std::span<const LasPoint> getPoints(size_t n) = 0;

        //equivalent to nPointsRemaining() > 0
        virtual bool hasMorePoints() const = 0;

        // Upper bound on the total number of points returned during a complete traversal of the stream.
        virtual size_t nPoints() const = 0;

        // Upper bound on the number of points that may still be returned before the stream is exhausted.
        virtual size_t nPointsRemaining() const = 0;

        //All points returned by this streamer are guaranteed to be in this CRS, assuming the native resolution of points is specified correctly
        virtual const CoordRef& getCoordRef() const = 0;

        //This extent is guaranteed to contain all points returned by getPoints(), but is not guaranteed to be the minimal such extent
        virtual const Extent& getExtent() const = 0;

        //Resets the streamer to the beginning of the point stream
        virtual void reset() = 0;
    protected:
        // If this is true, then the underlying storage of the points is such that
        // you may modify the points in place without violating correctness.
        // This value gives you permission to do a const_cast on the object returned by getPoints()
        virtual bool _canModifyInPlace() const = 0;
        static bool _canModifyInPlace(const LidarStreamer& streamer);
    };
}

#endif