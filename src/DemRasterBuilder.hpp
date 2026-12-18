#pragma once
#ifndef DEMRASTERBUILDER_HPP
#define DEMRASTERBUILDER_HPP

#include"algos_pch.hpp"

namespace lapis {
    

    //This class is intended to handle the fairly common case of needing to create a DEM raster for a specific extent
    //Given a large number of files, many of which do not overlap that extent
    class DemRasterBuilder {
        
    public:
        DemRasterBuilder() = default;


        class RasterConfig {
            friend class DemRasterBuilder;
        public:
            //overrides the CRS of just this raster
            RasterConfig& setCrs(const CoordRef& crs);
            //overrides the Z units of just this raster
            RasterConfig& setZUnits(const LinearUnit& zUnits);
        private:
            RasterConfig(DemRasterBuilder& parent, size_t index);
            DemRasterBuilder& _parent;
            size_t _index;
        };

        RasterConfig addRaster(const std::filesystem::path& filename);
        RasterConfig addRaster(const std::filesystem::path& filename, const Alignment& a);
        RasterConfig addRaster(const Raster<coord_t>& r);
        RasterConfig addRaster(Raster<coord_t>&& r);


        //Sets an override for the CRS of future rasters added to this builder
        //The CRS in the header of those rasters will be ignored, and replaced with this one
        //This will remain until setCrsOverride() is called again, or clearCrsOverride() is called
        void setCrsOverride(const CoordRef& crs);
        void clearCrsOverride();
        
        //Sets an override for the Z units of future rasters added to this builder
        //If this is not done, the Z units will be assumed to be the Z units of the CRS of the raster
        //This will remain until setZUnitsOverride() is called again, or clearZUnitsOverride() is called
        void setZUnitsOverride(const LinearUnit& zUnits);
        void clearZUnitsOverride();

        //Returns a raster covering the provided extent
        //The output raster will be in the crs of the extent
        //The cellsize of the output raster will be the finest cellsize of any input raster which overlaps the extent
        //If no rasters overlap the extent, std::runtime_error will be thrown
        //It is *not* an error if the extent is only partially covered
        //The units of the raster will be the z units of its CRS
        Raster<coord_t> build(const Extent& e) const;

        //As above, but the output raster will have its values in the specified units
        Raster<coord_t> build(const Extent& e, const LinearUnit& units) const;

        //Similar to the extent version
        //However, the alignment of the output is as specified, instead of being derived from the finest input raster
        Raster<coord_t> build(const Alignment& a) const;

        //As above, but the output raster will have its values in the specified units
        Raster<coord_t> build(const Alignment& a, const LinearUnit& units) const;
    private:
        struct RasterMetadata {
            std::filesystem::path filename;
            Alignment alignment;
        };
        using RasterVariant = std::variant<RasterMetadata, Raster<coord_t>>;
        struct RasterOverride {
            RasterVariant variant;
            bool manuallySetZ = false;
            bool manuallySetCrs = false;
        };
        std::vector<RasterOverride> _rasters;
        std::optional<CoordRef> _rasterCrsOverride;
        std::optional<LinearUnit> _rasterZUnitsOverride;


        struct DemCandidate {
            size_t rasterIndex;
            Alignment projectedAlignment;
            coord_t projectedResolution;
        };
        std::vector<DemCandidate> _getOverlappingDems(const Extent& e) const;
        Raster<coord_t> _buildHelper(const Alignment& a, const std::vector<DemCandidate>& overlappingDems, const LinearUnit& outUnits) const;
    };
}

#endif