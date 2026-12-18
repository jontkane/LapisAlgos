#pragma once
#ifndef LIDAR_STREAMER_CONVERT_UNITS_HPP
#define LIDAR_STREAMER_CONVERT_UNITS_HPP

#include"LidarStreamer.hpp"

namespace lapis {
    class LidarStreamerConvertZUnits : public LidarStreamer {
    public:
        LidarStreamerConvertZUnits(std::unique_ptr<LidarStreamer>&& source, const LinearUnit& outUnit);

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
        LinearUnitConverter _converter;
        CoordRef _crs;
        Extent _e;
        std::vector<LasPoint> _buffer;
    };
}

#endif