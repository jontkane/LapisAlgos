#include"NormalizeByRaster.hpp"

namespace lapis {
    NormalizeByRaster::NormalizeByRaster(std::unique_ptr<LidarStreamer> streamer, const Raster<coord_t>& r)
        : _source(std::move(streamer)), _raster(r) {}
    NormalizeByRaster::NormalizeByRaster(std::unique_ptr<LidarStreamer> streamer, Raster<coord_t>&& r)
        : _source(std::move(streamer)), _raster(std::move(r)) {}
    const std::span<const LasPoint> NormalizeByRaster::getPoints(size_t n)
    {
        _buffer.clear();
        const std::span<const LasPoint> points = _source->getPoints(n);
        _buffer.reserve(points.size());
        for (const LasPoint& p : points) {
            auto elev = _raster.extract(p.x, p.y, ExtractMethod::bilinear);
            if (!elev.has_value()) {
                continue;
            }
            LasPoint np = p;
            np.z -= elev.value();
            _buffer.push_back(np);
        }
        return _buffer;
    }
    bool NormalizeByRaster::hasMorePoints() const
    {
        return _source->hasMorePoints();
    }
    size_t NormalizeByRaster::nPoints() const
    {
        return _source->nPoints();
    }
    size_t NormalizeByRaster::nPointsRemaining() const
    {
        return _source->nPointsRemaining();
    }
    const CoordRef& NormalizeByRaster::getCoordRef() const
    {
        return _source->getCoordRef();
    }
    const Extent& NormalizeByRaster::getExtent() const
    {
        return _source->getExtent();
    }
    void NormalizeByRaster::reset()
    {
        _source->reset();
    }
    bool NormalizeByRaster::_canModifyInPlace() const
    {
        return true;
    }
}