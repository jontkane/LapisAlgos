#include"DemRasterBuilder.hpp"
#include"Diagnostics.hpp"

namespace lapis {
    DemRasterBuilder::RasterConfig DemRasterBuilder::addRaster(const std::filesystem::path& filename)
    {
        Alignment a = Alignment{ filename.string() };
        return addRaster(filename, a);
    }
    DemRasterBuilder::RasterConfig DemRasterBuilder::addRaster(const std::filesystem::path& filename, const Alignment& a)
    {
        RasterOverride ro;
        ro.variant = RasterMetadata{ filename, a };
        RasterMetadata& md = std::get<RasterMetadata>(ro.variant);
        if (_rasterCrsOverride.has_value()) {
            ro.manuallySetCrs = true;
            md.alignment.defineCRS(_rasterCrsOverride.value());
        }
        if (_rasterZUnitsOverride.has_value()) {
            ro.manuallySetZ = true;
            md.alignment.setZUnits(_rasterZUnitsOverride.value());
        }
        _rasters.push_back(std::move(ro));
        return RasterConfig(*this, _rasters.size() - 1);
    }
    DemRasterBuilder::RasterConfig DemRasterBuilder::addRaster(const Raster<coord_t>& r)
    {
        RasterOverride ro;
        ro.variant = r;
        Raster<coord_t>& rr = std::get<Raster<coord_t>>(ro.variant);
        if (_rasterCrsOverride.has_value()) {
            ro.manuallySetCrs = true;
            rr.defineCRS(_rasterCrsOverride.value());
        }
        if (_rasterZUnitsOverride.has_value()) {
            ro.manuallySetZ = true;
            rr.setZUnits(_rasterZUnitsOverride.value());
        }
        _rasters.push_back(std::move(ro));
        return RasterConfig(*this, _rasters.size() - 1);
    }
    DemRasterBuilder::RasterConfig DemRasterBuilder::addRaster(Raster<coord_t>&& r)
    {
        RasterOverride ro;
        if (_rasterCrsOverride.has_value()) {
            ro.manuallySetCrs = true;
            r.defineCRS(_rasterCrsOverride.value());
        }
        if (_rasterZUnitsOverride.has_value()) {
            ro.manuallySetZ = true;
            r.setZUnits(_rasterZUnitsOverride.value());
        }
        ro.variant = std::move(r);
        _rasters.push_back(std::move(ro));
        return RasterConfig(*this, _rasters.size() - 1);
    }

    void DemRasterBuilder::setCrsOverride(const CoordRef& crs)
    {
        _rasterCrsOverride = crs;
    }
    void DemRasterBuilder::clearCrsOverride()
    {
        _rasterCrsOverride.reset();
    }
    void DemRasterBuilder::setZUnitsOverride(const LinearUnit& zUnits)
    {
        _rasterZUnitsOverride = zUnits;
    }
    void DemRasterBuilder::clearZUnitsOverride()
    {
        _rasterZUnitsOverride.reset();
    }
    DemRasterBuilder::RasterConfig::RasterConfig(DemRasterBuilder& parent, size_t index)
        : _parent(parent), _index(index)
    {}
    DemRasterBuilder::RasterConfig& DemRasterBuilder::RasterConfig::setCrs(const CoordRef& crs)
    {
        RasterOverride& ro = _parent._rasters[_index];
        RasterVariant& rv = ro.variant;

        std::optional<LinearUnit> oldZUnits;

        if (std::holds_alternative<RasterMetadata>(rv)) {
            RasterMetadata& md = std::get<RasterMetadata>(rv);
            if (ro.manuallySetZ) {
                oldZUnits = md.alignment.crs().getZUnits();
            }
            md.alignment.defineCRS(crs);
            if (oldZUnits.has_value()) {
                md.alignment.setZUnits(oldZUnits.value());
            }
        }
        else {
            Raster<coord_t>& r = std::get<Raster<coord_t>>(rv);
            if (ro.manuallySetZ) {
                oldZUnits = r.crs().getZUnits();
            }
            r.defineCRS(crs);
            if (oldZUnits.has_value()) {
                r.setZUnits(oldZUnits.value());
            }
        }

        ro.manuallySetCrs = true;
        return *this;
    }
    DemRasterBuilder::RasterConfig& DemRasterBuilder::RasterConfig::setZUnits(const LinearUnit& zUnits)
    {
        RasterOverride& ro = _parent._rasters[_index];
        RasterVariant& rv = ro.variant;

        if (std::holds_alternative<RasterMetadata>(rv)) {
            RasterMetadata& md = std::get<RasterMetadata>(rv);
            md.alignment.setZUnits(zUnits);
        }
        else {
            Raster<coord_t>& r = std::get<Raster<coord_t>>(rv);
            r.setZUnits(zUnits);
        }

        ro.manuallySetZ = true;
        return *this;
    }

    Raster<coord_t> DemRasterBuilder::build(const Extent& e) const {
        return build(e, e.crs().getZUnits());
    }
    Raster<coord_t> DemRasterBuilder::build(const Extent& e, const LinearUnit& units) const
    {
        std::vector<DemCandidate> overlappingDems = _getOverlappingDems(e);

        Alignment finalAlign = overlappingDems.front().projectedAlignment;
        finalAlign = extendAlignment(finalAlign, e, SnapType::out);
        finalAlign = cropAlignment(finalAlign, e, SnapType::out);

        //an intentional and unfortunate double-call to _getOverlappingDems, because finalAlign may be slightly larger than e.
        return build(finalAlign, units);
    }

    std::vector<DemRasterBuilder::DemCandidate> DemRasterBuilder::_getOverlappingDems(const Extent& e) const
    {
        std::vector<DemCandidate> overlappingDems;
        
        for (size_t i = 0; i < _rasters.size(); ++i) {
            const RasterOverride& ro = _rasters[i];
            const RasterVariant& rv = ro.variant;

            Alignment projA;

            if (std::holds_alternative<RasterMetadata>(rv)) {
                const RasterMetadata& md = std::get<RasterMetadata>(rv);

                const Alignment& a = md.alignment;

                Extent projE = projectExtentOuter(a, e.crs());

                if (!projE.overlaps(e)) {
                    continue;
                }

                projA = transformAlignment(a, e.crs());
                
            }
            else {
                const Raster<coord_t>& dem = std::get<Raster<coord_t>>(rv);

                Extent projE = projectExtentOuter(dem, e.crs());

                if (!projE.overlaps(e)) {
                    continue;
                }
                projA = transformAlignment(dem, e.crs());
            }
            overlappingDems.emplace_back(i, projA, std::min(projA.xres(), projA.yres()));
        }

        if (!overlappingDems.size()) {
            throw std::runtime_error("No DEM rasters overlap the chosen extent");
        }

        std::stable_sort(overlappingDems.begin(), overlappingDems.end(), [](const DemCandidate& a, const DemCandidate& b) {
            return a.projectedResolution < b.projectedResolution;
            });

        return overlappingDems;
    }

    Raster<coord_t> DemRasterBuilder::build(const Alignment& a) const
    {
        return build(a, a.crs().getZUnits());
    }
    Raster<coord_t> DemRasterBuilder::build(const Alignment& a, const LinearUnit& units) const
    {
        return _buildHelper(a, _getOverlappingDems(a), units);
    }

    Raster<coord_t> DemRasterBuilder::_buildHelper(const Alignment& a, const std::vector<DemCandidate>& overlappingDems, const LinearUnit& outUnits) const
    {
        Raster<coord_t> finalDem{ a };
        finalDem.setZUnits(outUnits);

        for (const DemCandidate& demCandidate : overlappingDems) {
            const RasterOverride& ro = _rasters[demCandidate.rasterIndex];
            const RasterVariant& rv = ro.variant;

            Raster<coord_t> dem;
            if (std::holds_alternative<RasterMetadata>(rv)) {
                const RasterMetadata& md = std::get<RasterMetadata>(rv);

                Extent projE = projectExtentOuter(a, md.alignment.crs());
                coord_t bufferAmount = std::max(md.alignment.xres(), md.alignment.yres());
                projE = bufferExtent(projE, bufferAmount);

                try {
                    dem = Raster<coord_t>{ md.filename.string(), md.alignment.crs(), projE, SnapType::out };
                }
                catch (InvalidRasterFileException& e) {
                    std::string msg = "Failed to open file " + md.filename.string() + ": " + e.what();
                    emitLapisAlgosDiagnostic(DiagnosticLevel::Error, msg);
                    continue;
                }
                catch (const OutsideExtentException&) {
                    continue;
                }
            }
            else {
                const Raster<coord_t>& r = std::get<Raster<coord_t>>(rv);
                Extent projE = projectExtentOuter(a, r.crs());
                coord_t bufferAmount = std::max(r.xres(), r.yres());
                projE = bufferExtent(projE, bufferAmount);
                dem = cropRaster(r, projE, SnapType::out);
            }

            LinearUnitConverter converter{ dem.crs().getZUnits(), outUnits };
            if (converter.convertOne(1) != 1) {
                auto values = dem.data().value();
                converter.convertManyInPlace(values.data(), values.size());
                dem.setZUnits(outUnits);
            }


            if (!dem.consistentAlignment(finalDem)) {
                dem = resampleRaster(dem, finalDem, ExtractMethod::bilinear);
            }
            finalDem.overlay(dem, [](coord_t a, coord_t b) { return a; });
        }

        return finalDem;
    }
}