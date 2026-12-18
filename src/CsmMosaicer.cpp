#include"CsmMosaicer.hpp"
#include"Diagnostics.hpp"

namespace lapis {
    void CsmMosaicer::addRaster(const std::filesystem::path& filename)
    {
        Alignment a{ filename.string() };
        _rasters.emplace_back(RasterMetadata{ filename, a });
    }
    void CsmMosaicer::addRaster(const std::filesystem::path& filename, const Alignment& a)
    {
        _rasters.emplace_back(RasterMetadata{ filename, a });
    }
    void CsmMosaicer::addRaster(const Raster<csm_t>& r)
    {
        _rasters.emplace_back(r);
    }

    void CsmMosaicer::addRaster(Raster<csm_t>&& r)
    {
        _rasters.emplace_back(std::move(r));
    }

    Raster<csm_t> CsmMosaicer::mosaic(const Alignment& a, const CsmMergeFunc& mergeFunc) const
    {

        if (!mergeFunc) {
            throw std::invalid_argument("mergeFunc must be a valid function");
        }

        Raster<csm_t> outRaster{ a };

        for (const auto& rasterVariant : _rasters) {
            Alignment otherAlign;
            Raster<csm_t> otherRaster;
            if (std::holds_alternative<RasterMetadata>(rasterVariant)) {
                const auto& metadata = std::get<RasterMetadata>(rasterVariant);
                otherAlign = metadata.alignment;
            }
            else {
                const auto& r = std::get<Raster<csm_t>>(rasterVariant);
                otherAlign = r;
            }

            Extent projE = projectExtentOuter(a, otherAlign.crs());

            if (!projE.overlaps(otherAlign)) {
                continue;
            }

            if (std::holds_alternative<RasterMetadata>(rasterVariant)) {
                const auto& metadata = std::get<RasterMetadata>(rasterVariant);
                try {
                    //buffering to make sure the call to resampleRaster() has fewer edge effects
                    //std::min is appropriate; SnapType::out will expand. In theory, any nonzero number is sufficient to buffer by at least one cell
                    //this ensures buffering by exactly one cell
                    projE = bufferExtent(projE, std::min(metadata.alignment.xres(), metadata.alignment.yres()));
                    otherRaster = Raster<csm_t>{ metadata.filename.string(), projE, SnapType::out };
                }
                catch (const InvalidRasterFileException& e) {
                    std::string msg = "Failed to open file " + metadata.filename.string() + ": " + e.what();
                    emitLapisAlgosDiagnostic(DiagnosticLevel::Error, msg);
                    continue;
                }
            }
            else {
                const auto& r = std::get<Raster<csm_t>>(rasterVariant);
                otherRaster = cropRaster(r, projE, SnapType::out);
            }

            //this slightly weird structure is to avoid double calling consistentAlignment(), both here and inside overlay()
            try {
                outRaster.overlay(otherRaster, mergeFunc);
            }
            catch (AlignmentMismatchException) {
                otherRaster = resampleRaster(otherRaster, a, ExtractMethod::bilinear);
                outRaster.overlay(otherRaster, mergeFunc);
            }
        }
        return outRaster;
    }

    Raster<csm_t> CsmMosaicer::mosaicAligned(const Alignment& a, const CsmMergeFunc& mergeFunc) const
    {
        if (!mergeFunc) {
            throw std::invalid_argument("mergeFunc must be a valid function");
        }

        Raster<csm_t> outRaster{ a };
        Alignment noCrsAlign{ a };
        noCrsAlign.defineCRS(CoordRef());

        for (const auto& rasterVariant : _rasters) {
            Alignment otherAlign;
            Raster<csm_t> otherRaster;
            if (std::holds_alternative<RasterMetadata>(rasterVariant)) {
                const auto& metadata = std::get<RasterMetadata>(rasterVariant);
                otherAlign = metadata.alignment;
            }
            else {
                const auto& r = std::get<Raster<csm_t>>(rasterVariant);
                otherAlign = r;
            }

            otherAlign.defineCRS(a.crs());
            if (!a.overlaps(otherAlign)) {
                continue;
            }
            if (!a.consistentAlignment(otherAlign)) {
                throw AlignmentMismatchException("Alignment mismatch in mosaicAssumeAligned");
            }


            if (std::holds_alternative<RasterMetadata>(rasterVariant)) {
                const auto& metadata = std::get<RasterMetadata>(rasterVariant);
                try {
                    otherRaster = Raster<csm_t>{ metadata.filename.string(), a.crs(), a, SnapType::out };
                }
                catch (const InvalidRasterFileException& e) {
                    std::string msg = "Failed to open file " + metadata.filename.string() + ": " + e.what();
                    emitLapisAlgosDiagnostic(DiagnosticLevel::Error, msg);
                    continue;
                }
            } else {
                const auto& r = std::get<Raster<csm_t>>(rasterVariant);
                otherRaster = cropRaster(r, noCrsAlign, SnapType::out);
            }


            otherRaster.defineCRS(a.crs());
            outRaster.overlay(otherRaster, mergeFunc);
        }

        return outRaster;
    }

}