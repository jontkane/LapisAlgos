#pragma once
#ifndef CSMFILLER_HPP
#define CSMFILLER_HPP

#include"algos_pch.hpp"
#include"algos_types.hpp"

namespace lapis {
    class CsmFiller {
    public:
        CsmFiller(int neighborsNeeded, coord_t lookDistCsmXYUnits);

        Raster<csm_t> operator()(const Raster<csm_t>& raster) const;

        //A helper function for withFill(). Generally not intended for direct use, but can be used to fill holes in a raster using another raster as a source of valid values
        //source and destination must have the same alignment
        void fillHolesFrom(const Raster<csm_t>& source, Raster<csm_t>& destination) const;

    private:
        int _neighborsNeeded;
        coord_t _lookDistCsmXYUnits;
    };

    //Returns a callable suitable for CsmPipeline which performs hole-filling 'in conjunction' with another processing step
    //For example, if you're doing both smoothing and filling, either order is slightly wrong:
    //you typically want both smoothing and filling to use the original values of the raster
    //this callable will use the values of the raster from before processor to fill the remaining holes
    //it will only fill holes that are present both before and after the processor, in case it intentionally adds holes
    template<class Processor>
    auto withFill(Processor processor, CsmFiller filler)
    {
        return [
            processor = std::move(processor),
            filler = std::move(filler)
        ](const Raster<csm_t>& source) {
            auto result = processor(source);
            filler.fillHolesFrom(source, result);
            return result;
            };
    }
}

#endif