#include"LidarStreamerDoNothingDecorator.hpp"

namespace lapis {
    LidarStreamerDoNothing::LidarStreamerDoNothing(std::unique_ptr<LidarStreamer> streamer) : _source(std::move(streamer)) {}
    const std::span<const LasPoint> LidarStreamerDoNothing::getPoints(size_t n) {
        return _source->getPoints(n);
    }
    bool LidarStreamerDoNothing::hasMorePoints() const {
        return _source->hasMorePoints();
    }
    size_t LidarStreamerDoNothing::nPoints() const {
        return _source->nPoints();
    }
    size_t LidarStreamerDoNothing::nPointsRemaining() const {
        return _source->nPointsRemaining();
    }
    const CoordRef& LidarStreamerDoNothing::getCoordRef() const {
        return _source->getCoordRef();
    }
    const Extent& LidarStreamerDoNothing::getExtent() const
    {
        return _source->getExtent();
    }
    void LidarStreamerDoNothing::reset() {
        _source->reset();
    }
    bool LidarStreamerDoNothing::_canModifyInPlace() const
    {
        return LidarStreamer::_canModifyInPlace(*_source);
    }
}