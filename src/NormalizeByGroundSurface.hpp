#pragma once
#ifndef NORMALIZE_BY_GROUND_SURFACE_HPP
#define NORMALIZE_BY_GROUND_SURFACE_HPP

#include"LidarStreamer.hpp"
#include"GroundSurface.hpp"

namespace lapis {

    //A decorator which attempts to normalize the Z values of the lidar points using a provided GroundSurface
    //The ground surface must be the same horizontal crs as the source LidarStreamer
    //It is the caller's responsibility to ensure that the extent of the surface is appropriate for the streamer
    class NormalizeByGroundSurface : public LidarStreamer {
    public:
        NormalizeByGroundSurface(std::unique_ptr<LidarStreamer>&& streamer, const std::shared_ptr<const GroundSurface> groundSurface);

        const std::span<const LasPoint> getPoints(size_t n) override;
        bool hasMorePoints() const override;
        size_t nPoints() const override;
        size_t nPointsRemaining() const override;
        const CoordRef& getCoordRef() const override;
        const Extent& getExtent() const override;
        void reset() override;

    protected:
        bool _canModifyInPlace() const override;
    private:
        std::unique_ptr<LidarStreamer> _source;
        std::shared_ptr<const GroundSurface> _surface;

        //Converts *from* the units of the surface *to* the units of the source
        LinearUnitConverter _zConverter;

        std::vector<LasPoint> _buffer;
    };
}

#endif