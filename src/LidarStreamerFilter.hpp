#pragma once
#ifndef LIDARSTREAMERFILTER_HPP
#define LIDARSTREAMERFILTER_HPP

#include"LidarStreamer.hpp"

namespace lapis {

    //This class is a predicated-based filter for LidarStreamer
    //PRED should be a callable that takes a const LasPoint& and returns bool
    //points that return false will be filtered out of the stream
    //This class assumes the predicate is stateless and will always return the same value for the same point
    template<class PRED> requires std::predicate<const PRED&, const LasPoint&>
    class LidarStreamerFilter : public LidarStreamer {
    public:
        LidarStreamerFilter(std::unique_ptr<LidarStreamer>&& source, PRED pred) : _source(std::move(source)), _pred(std::move(pred)) {
            if (!_source) {
                throw std::invalid_argument("source cannot be null");
            }
        }
        const std::span<const LasPoint> getPoints(size_t n) override {
            if (!_source->hasMorePoints()) {
                return {};
            }
            if (LidarStreamer::_canModifyInPlace(*_source)) {
                auto points = _source->getPoints(n);
                LasPoint* writePtr = const_cast<LasPoint*>(points.data());
                size_t writeIdx = 0;
                for (size_t i = 0; i < points.size(); ++i) {
                    if (_pred(points[i])) {
                        if (i != writeIdx) {
                            writePtr[writeIdx] = points[i];
                        }
                        ++writeIdx;
                    }
                }
                return std::span<const LasPoint>(points.data(), writeIdx);
            }
            else {
                _buffer.clear();
                auto points = _source->getPoints(n);
                _buffer.reserve(points.size());
                for (const auto& point : points) {
                    if (_pred(point)) {
                        _buffer.push_back(point);
                    }
                }
                return _buffer;
            }
        }
        bool hasMorePoints() const override { return _source->hasMorePoints(); }
        size_t nPoints() const override { return _source->nPoints(); }
        size_t nPointsRemaining() const override { return _source->nPointsRemaining(); }
        const CoordRef& getCoordRef() const override { return _source->getCoordRef(); }
        const Extent& getExtent() const override { return _source->getExtent(); }
        void reset() override { _source->reset(); }
    protected:
        bool _canModifyInPlace() const override { return true; }
    private:
        std::unique_ptr<LidarStreamer> _source;
        PRED _pred;
        std::vector<LasPoint> _buffer;
    };

    //A helper function to assist with type deduction
    template<class PRED>
    std::unique_ptr<LidarStreamer> filterStreamer(std::unique_ptr<LidarStreamer> source, PRED predicate)
    {
        return std::make_unique<LidarStreamerFilter<PRED>>(std::move(source),std::move(predicate));
    }

    //A number of common predicates

    inline constexpr auto alwaysTrueFilter =
        [](const LasPoint&) noexcept {
        return true;
        };

    inline constexpr auto alwaysFalseFilter =
        [](const LasPoint&) noexcept {
        return false;
        };

    inline constexpr auto withheldFilter =
        [](const LasPoint& point) noexcept {
        return !point.withheld();
        };

    inline constexpr auto firstReturnFilter =
        [](const LasPoint& point) noexcept {
        return point.returnNumber == 1;
        };

    inline constexpr auto onlyReturnFilter =
        [](const LasPoint& point) noexcept {
        return point.numberOfReturns == 1;
        };

    class ClassWhitelistFilter {
    public:
        ClassWhitelistFilter(const std::unordered_set<uint8_t>& whitelist) {
            for (uint8_t cls : whitelist) {
                _whitelist.set(cls);
            }
        }

        bool operator()(const LasPoint& point) const {
            return _whitelist.test(point.classification);
        }
    private:
        std::bitset<256> _whitelist;
    };
    class ClassBlacklistFilter {
    public:
        ClassBlacklistFilter(
            const std::unordered_set<uint8_t>& blacklist
        ) {
            for (uint8_t c : blacklist) {
                _blacklist.set(c);
            }
        }

        bool operator()(const LasPoint& point) const noexcept {
            return !_blacklist[point.classification];
        }

    private:
        std::bitset<256> _blacklist;
    };
    class MaxScanAngleFilter {
    public:
        MaxScanAngleFilter(double maxscan) : _maxscan(maxscan) {
            if (!std::isfinite(_maxscan) || _maxscan <= 0) {
                throw std::invalid_argument("Invalid LiDAR maximum scan angle");
            }
        }
        bool operator()(const LasPoint& point) const {
            return std::abs(point.scanAngle()) <= _maxscan;
        }
    private:
        double _maxscan;
    };

    //this one should generally be applied after ground normalization
    class MinMaxFilter {
    public:
        MinMaxFilter(double minZ, double maxZ) : _minZ(minZ), _maxZ(maxZ) {
            if (!(_minZ <= _maxZ) || !std::isfinite(_minZ) || !std::isfinite(_maxZ)) {
                throw std::invalid_argument("Invalid LiDAR minimum and maximum Z bounds");
            }
        }
        bool operator()(const LasPoint& point) const {
            return point.z >= _minZ && point.z <= _maxZ;
        }
    private:
        double _minZ;
        double _maxZ;
    };

    //this trio of predicates assume that the input AoI has the same CRS as the LidarStreamer; no checking is performed
    class ExtentFilter {
    public:
        ExtentFilter(const Extent& e) : _e(e) {}
        bool operator()(const LasPoint& point) const {
            return _e.contains(point.x, point.y);
        }
    private:
        Extent _e;
    };
    class PolygonFilter {
    public:
        PolygonFilter(const Polygon& p)
            : _p(p), _bbox(_p.boundingBox())
        {}

        bool operator()(const LasPoint& point) const {
            return _bbox.contains(point.x, point.y)
                && _p.containsPoint(point.x, point.y);
        }

    private:
        Polygon _p;
        Extent _bbox;
    };
    class MultiPolygonFilter {
    public:
        MultiPolygonFilter(const MultiPolygon& mp) : _mp(mp), _bbox(_mp.boundingBox()) {}
        bool operator()(const LasPoint& point) const {
            if (!_mp.boundingBox().contains(point.x, point.y)) {
                return false;
            }
            return _mp.containsPoint(point.x, point.y);
        }
    private:
        MultiPolygon _mp;
        Extent _bbox;
    };

    //produces a composite filter
    //The predicates will be applied in the order they're specified, and checking will short-circuit if any predicate returns false
    template<class... Predicates> requires (std::predicate<const Predicates&, const LasPoint&>&& ...)
    class CompositeFilter {
    public:
        CompositeFilter(Predicates... predicates) : _predicates(std::move(predicates)...) {}
        bool operator()(const LasPoint& point) const {
            return std::apply(
                [&point](const auto&... ps) {
                    return (ps(point) && ...);
                },
                _predicates
            );
        }
    private:
        std::tuple<Predicates...> _predicates;
    };
}

#endif