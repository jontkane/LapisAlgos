#include"CsmPipeline.hpp"

namespace lapis {
    CsmPipeline& CsmPipeline::add(Stage stage) {
        if (!stage) {
            throw std::invalid_argument("CsmPipeline stage cannot be null");
        }
        _stages.push_back(std::move(stage));
        return *this;
    }

    Raster<csm_t> CsmPipeline::apply(Raster<csm_t> raster) const {
        for (const auto& stage : _stages) {
            raster = stage(std::move(raster));
        }
        return raster;
    }
    Raster<csm_t> CsmPipeline::operator()(Raster<csm_t> raster) const
    {
        return apply(std::move(raster));
    }
}