#pragma once
#ifndef CSMBASE_HPP
#define CSMBASE_HPP

#include"algos_pch.hpp"
#include"algos_types.hpp"

namespace lapis {
    class CsmMaker {
    public:
        virtual ~CsmMaker() = default;


        virtual void addPoints(const std::span<const LasPoint>& points) = 0;

        //no bounds checking
        virtual void addPointsUnsafe(const std::span<const LasPoint>& points) = 0;

        //returns the CSM constructed from the points added so far
        //The CsmMaker may be in an invalid state after this call, and should not be used again
        //The alginment of the raster will generally be configured by the constructor of the specific implementation
        virtual Raster<csm_t> finish() = 0;
    };
}


#endif