#pragma once
#ifndef GROUNDSURFACERASTER_HPP
#define GROUNDSURFACERASTER_HPP

#include"GroundSurface.hpp"

namespace lapis {

    //An implementation of GroundSurface where the underlying data is a raster
    class GroundSurfaceRaster : public GroundSurface {
    public:

        GroundSurfaceRaster(std::shared_ptr<const Raster<coord_t>> r, LinearUnit zUnits);
        GroundSurfaceRaster(const Raster<coord_t>& r, LinearUnit zUnits);
        GroundSurfaceRaster(Raster<coord_t>&& r, LinearUnit zUnits);

        const CoordRef& crs() const override;
        const LinearUnit& zUnits() const override;
        const Extent& extent() const override;
        std::optional<coord_t> elevation(coord_t x, coord_t y) const override;

    private:
        std::shared_ptr<const Raster<coord_t>> _r;
        LinearUnit _zUnits;
    };
}

#endif