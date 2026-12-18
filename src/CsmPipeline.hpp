#pragma once
#ifndef CSM_PIPELINE_HPP
#define CSM_PIPELINE_HPP

#include"algos_pch.hpp"
#include"algos_types.hpp"

namespace lapis {

    //A class for storing a pipeline of CSM post-processing stages, such as smoothing and hole-filling
    class CsmPipeline {
    public:
        using Stage = std::function<Raster<csm_t>(Raster<csm_t>)>;

        CsmPipeline& add(Stage stage);
        
        //applies the stages in the order specified to the input raster and returns the result
        Raster<csm_t> apply(Raster<csm_t> raster) const;

        //an alias for apply()
        Raster<csm_t> operator()(Raster<csm_t> raster) const;

    private:
        std::vector<Stage> _stages;
    };
}

#endif