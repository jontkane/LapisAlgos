#include"LidarPipeline.hpp"

namespace lapis {
    LidarPipeline& LidarPipeline::addFactory(FactoryStage stage)
    {
        if (!stage) {
            throw std::invalid_argument("Cannot add an empty factory to LidarPipeline");
        }
        _stages.push_back(std::move(stage));
        return *this;
    }
    std::unique_ptr<LidarStreamer> LidarPipeline::apply(std::unique_ptr<LidarStreamer> base) const
    {
        if (!base) {
            throw std::invalid_argument("Cannot apply a LidarPipeline to a null base streamer");
        }
        for (const FactoryStage& stage : _stages) {
            base = stage(std::move(base));
            if (!base) {
                return nullptr;
            }
        }
        return base;
    }
    LidarPipeline& LidarPipeline::addNoiseWaterWithheldFilter()
    {
        static const std::unordered_set<uint8_t> blacklist =
        {
            7, //low noise
            9, //water
            18 //high noise
        };

        return add<LidarStreamerFilter>(CompositeFilter(
            withheldFilter,
            ClassBlacklistFilter(blacklist)
        ));
    }
}