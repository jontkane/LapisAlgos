#pragma once
#ifndef CSMMOSAICER_HPP
#define CSMMOSAICER_HPP

#include"algos_pch.hpp"
#include"CsmMaker.hpp"

namespace lapis {
    class CsmMosaicer {
    public:
        using CsmMergeFunc = std::function<csm_t(csm_t, csm_t)>;

        CsmMosaicer() = default;

        void addRaster(const std::filesystem::path& filename);

        //this variant is useful if you've already read the alignment of the raster, to avoid double-hitting the hard drive
        void addRaster(const std::filesystem::path& filename, const Alignment& a);

        void addRaster(const Raster<csm_t>& r);
        void addRaster(Raster<csm_t>&& r);

        //The input rasters which overlap a will be resampled to match a and overlaid, using mergeFunc in cells where multiple rasters have data
        //No unit conversion will be performed; it is the user's responsibility to ensure matching units.
        //Rasters that fail to open will be skipped, and a warning will be logged
        Raster<csm_t> mosaic(const Alignment& a, const CsmMergeFunc& mergeFunc) const;

        //as mosaic(), but there are two subtle differences
        //1. the input rasters are assumed to have the same CRS as a; if they don't, that is assumed to be incorrect metadata and recoverable
        //e.g., the fairly common case where writing a raster as a GeoTIFF and reading it back produces a subtly different CRS
        //2. if the alignments of the input rasters don't match (different resolution or origin), an exception is thrown.
        //resampling will never occur with this function
        Raster<csm_t> mosaicAligned(const Alignment& a, const CsmMergeFunc& mergeFunc) const;

    private:
        struct RasterMetadata {
            std::filesystem::path filename;
            Alignment alignment;
        };
        using RasterVariant = std::variant<RasterMetadata, Raster<csm_t>>;
        std::vector<RasterVariant> _rasters;
    };
}

#endif