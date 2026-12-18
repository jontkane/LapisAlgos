#pragma once
#ifndef CSMMAXHEIGHT_HPP
#define CSMMAXHEIGHT_HPP

#include"algos_pch.hpp"
#include"CsmMaker.hpp"

namespace lapis {

    //A simple CSM algorithm, where the value of each cell is the maximum observed height of points in that cell
    //The footprint variable allows you to treat points as circles rather than true points
    //The circle is approximated as 8 points in each cardinal and intercardinal direction, with a distance of footprint/2 from the point
    //This only functions if the footprint radius is smaller than the cell size
    class CsmMaxHeight : public CsmMaker {
    public:
        CsmMaxHeight(const Alignment& a, coord_t footprintDiameterCsmXYUnits = 0);
        void addPoints(const std::span<const LasPoint>& points) override;
        void addPointsUnsafe(const std::span<const LasPoint>& points) override;

        //The raster returned by finish() may be slightly larger than requested in the alignment
        //if the footprint is nonzero, because the footprint may extend beyond the requested bounds
        Raster<csm_t> finish() override;
    private:
        Raster<csm_t> _r;
        coord_t _footprintRadius;

        struct XYEpsilon {
            coord_t x, y, epsilon;
        };
        std::vector<XYEpsilon> _circle;
    };
}

#endif