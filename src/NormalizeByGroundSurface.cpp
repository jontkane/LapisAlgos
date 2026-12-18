#include"NormalizeByGroundSurface.hpp"


namespace lapis {
    NormalizeByGroundSurface::NormalizeByGroundSurface(std::unique_ptr<LidarStreamer>&& streamer, const std::shared_ptr<const GroundSurface> groundSurface)
    {
        if (!streamer) {
            throw std::invalid_argument("streamer must not be null");
        }
        if (!groundSurface) {
            throw std::invalid_argument("groundSurface must not be null");
        }

        if (!streamer->getCoordRef().isConsistentHoriz(groundSurface->crs())) {
            throw std::invalid_argument("streamer and groundSurface must have consistent horizontal coordinate systems");
        }

        _source = std::move(streamer);
        _surface = std::move(groundSurface);

        _zConverter = LinearUnitConverter(_surface->zUnits(), _source->getCoordRef().getZUnits());
    }
    const std::span<const LasPoint> NormalizeByGroundSurface::getPoints(size_t n)
    {
        const std::span<const LasPoint> points = _source->getPoints(n);
        _buffer.clear();
        _buffer.reserve(points.size());
        for (const LasPoint& p : points) {
            std::optional<coord_t> elev = _surface->elevation(p.x, p.y);
            if (!elev.has_value()) {
                continue;
            }
            LasPoint np = p;
            np.z -= _zConverter.convertOne(elev.value());
            _buffer.push_back(np);
        }
        return _buffer;
    }
    bool NormalizeByGroundSurface::hasMorePoints() const
    {
        return _source->hasMorePoints();
    }
    size_t NormalizeByGroundSurface::nPoints() const
    {
        return _source->nPoints();
    }
    size_t NormalizeByGroundSurface::nPointsRemaining() const
    {
        return _source->nPointsRemaining();
    }
    const CoordRef& NormalizeByGroundSurface::getCoordRef() const
    {
        return _source->getCoordRef();
    }
    const Extent& NormalizeByGroundSurface::getExtent() const
    {
        return _source->getExtent();
    }
    void NormalizeByGroundSurface::reset()
    {
        _source->reset();
    }
    bool NormalizeByGroundSurface::_canModifyInPlace() const
    {
        return true;
    }
}