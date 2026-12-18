#include"LidarStreamerConvertZUnits.hpp"

namespace lapis {
    LidarStreamerConvertZUnits::LidarStreamerConvertZUnits(std::unique_ptr<LidarStreamer>&& source, const LinearUnit& outUnit)
    {
        if (!source) {
            throw std::invalid_argument("source cannot be null");
        }
        _source = std::move(source);
        _converter = LinearUnitConverter(_source->getCoordRef().getZUnits(), outUnit);
        _crs = _source->getCoordRef();
        _crs.setZUnits(outUnit);
        _e = _source->getExtent();
        _e.setZUnits(outUnit);
    }
    const std::span<const LasPoint> LidarStreamerConvertZUnits::getPoints(size_t n)
    {
        auto points = _source->getPoints(n);

        if (points.empty()) {
            return points;
        }
        if (_converter.convertOne(1.) == 1.) {
            return points;
        }

        std::span<LasPoint> mutablePoints;

        if (LidarStreamer::_canModifyInPlace(*_source)) {
            mutablePoints = std::span<LasPoint>(const_cast<LasPoint*>(points.data()),points.size());
        }
        else {
            _buffer.assign(points.begin(), points.end());
            mutablePoints = _buffer;
        }

        for (auto& point : mutablePoints) {
            point.z = _converter.convertOne(point.z);
        }

        return mutablePoints;
    }
    bool LidarStreamerConvertZUnits::hasMorePoints() const
    {
        return _source->hasMorePoints();
    }
    size_t LidarStreamerConvertZUnits::nPoints() const
    {
        return _source->nPoints();
    }
    size_t LidarStreamerConvertZUnits::nPointsRemaining() const
    {
        return _source->nPointsRemaining();
    }
    const CoordRef& LidarStreamerConvertZUnits::getCoordRef() const
    {
        return _crs;
    }
    const Extent& LidarStreamerConvertZUnits::getExtent() const
    {
        return _e;
    }
    void LidarStreamerConvertZUnits::reset()
    {
        _source->reset();
    }
    bool LidarStreamerConvertZUnits::_canModifyInPlace() const
    {
        if (_converter.convertOne(1.) == 1.) {
            return LidarStreamer::_canModifyInPlace(*_source);
        }
        return true;
    }
}