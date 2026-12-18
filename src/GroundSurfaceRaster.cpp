#include"GroundSurfaceRaster.hpp"

namespace lapis {
    GroundSurfaceRaster::GroundSurfaceRaster(std::shared_ptr<const Raster<coord_t>> r, LinearUnit zUnits)
        : _r(r), _zUnits(zUnits)
    {
        if (!r) {
            throw std::invalid_argument("r must not be null");
        }
    }
    GroundSurfaceRaster::GroundSurfaceRaster(const Raster<coord_t>&r, LinearUnit zUnits)
        : _r(std::make_shared<const Raster<coord_t>>(r)), _zUnits(zUnits)
    {}
    GroundSurfaceRaster::GroundSurfaceRaster(Raster<coord_t>&& r, LinearUnit zUnits)
        : _r(std::make_shared<const Raster<coord_t>>(std::move(r))), _zUnits(zUnits)
    {}
    const CoordRef& GroundSurfaceRaster::crs() const
    {
        return _r->crs();
    }
    const LinearUnit& GroundSurfaceRaster::zUnits() const
    {
        return _zUnits;
    }
    const Extent& GroundSurfaceRaster::extent() const
    {
        return *_r;
    }
    std::optional<coord_t> GroundSurfaceRaster::elevation(coord_t x, coord_t y) const
    {
        return _r->extract(x, y, ExtractMethod::bilinear);
    }
}