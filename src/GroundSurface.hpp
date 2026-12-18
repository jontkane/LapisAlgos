#pragma once
#ifndef GROUNDSURFACE_HPP
#define GROUNDSURFACE_HPP

#include"algos_pch.hpp"

namespace lapis {

    //A class abstracting various ground model algorithms
    //At its core, it is simply a way to query the estimated elevation of the ground at a given point
    class GroundSurface {
    public:
        virtual ~GroundSurface() = default;

        //Returns the crs of this ground surface
        //In particular, this is the crs that the x/y coordinates passed to elevation() are expected to be in
        virtual const CoordRef& crs() const = 0;

        //Returns the units of values returned by elevation()
        virtual const LinearUnit& zUnits() const = 0;

        //Returns an extent in which calls to elevation() are guaranteed to be reasonable
        //This does not guarantee that calls within the extent will have a value
        //It is implementation-specific whether calls outside the extent are guaranteed to be std::nullopt or may sometimes return a value
        //this extent will have the same coordinates as crs()
        //Implementations of this function must be thread-safe with concurrent calls to elevation()
        //This function must always return a finite number or std::nullopt. Infinite or nan values should return nullopt instead
        virtual const Extent& extent() const = 0;

        //Returns the estimated elevation of the ground at the given point
        //See the comments of the above functions for details
        virtual std::optional<coord_t> elevation(coord_t x, coord_t y) const = 0;
    };
}


#endif