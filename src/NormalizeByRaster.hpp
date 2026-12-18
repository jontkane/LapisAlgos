#pragma once
#ifndef NORMALIZEBYRASTER_HPP
#define NORMALIZEBYRASTER_HPP

#include"algos_pch.hpp"
#include"LidarStreamer.hpp"

namespace lapis {
    class NormalizeByRaster : public LidarStreamer {
    public:
        NormalizeByRaster(std::unique_ptr<LidarStreamer> streamer, const Raster<coord_t>& r);
        NormalizeByRaster(std::unique_ptr<LidarStreamer> streamer, Raster<coord_t>&& r);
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
        Raster<coord_t> _raster;
        std::vector<LasPoint> _buffer;
    };
}

#endif