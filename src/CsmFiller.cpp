#include"CsmFiller.hpp"

namespace lapis {
    CsmFiller::CsmFiller(int neighborsNeeded, coord_t lookDistCsmXYUnits)
        : _neighborsNeeded(neighborsNeeded), _lookDistCsmXYUnits(lookDistCsmXYUnits) {
        if (neighborsNeeded < 0 || neighborsNeeded > 8) {
            throw std::invalid_argument(
                "neighborsNeeded must be between 0 and 8");
        }

        if (!std::isfinite(lookDistCsmXYUnits) ||
            lookDistCsmXYUnits < 0) {
            throw std::invalid_argument(
                "Search distance must be finite and nonnegative");
        }
    }
    Raster<csm_t> CsmFiller::operator()(const Raster<csm_t>& r) const
    {
        Raster<csm_t> out{ r };
        fillHolesFrom(r, out);
        return out;
    }
    void CsmFiller::fillHolesFrom(const Raster<csm_t>& source, Raster<csm_t>& destination) const
    {
        if (&source == &destination) {
            throw std::invalid_argument("Source and destination must be distinct rasters");
        }
        if (!source.isSameAlignment(destination)) {
            throw AlignmentMismatchException("Source and destination rasters must have the same dimensions");
        }

        int maxMisses = 8 - _neighborsNeeded;
        coord_t xres = source.xres();
        coord_t yres = source.yres();
        coord_t diagonal = std::sqrt(xres * xres + yres * yres);
        rowcol_t northSouthPixelDist = static_cast<rowcol_t>(std::min(std::ceil(_lookDistCsmXYUnits / yres), static_cast<coord_t>(source.nrow())));
        rowcol_t eastWestPixelDist = static_cast<rowcol_t>(std::min(std::ceil(_lookDistCsmXYUnits / xres), static_cast<coord_t>(source.ncol())));
        rowcol_t diagonalFillDist = static_cast<rowcol_t>(std::min(std::ceil(_lookDistCsmXYUnits / diagonal), 
            std::max(static_cast<coord_t>(source.nrow()), static_cast<coord_t>(source.ncol()))));

        struct Direction {
            rowcol_t rowDir, colDir;
        };
        static std::vector<Direction> directions = {
            { 0,1 },{ 0,-1 },{ 1,0 },{ -1,0 },
            { 1,1 },{ 1,-1 },{ -1,1 },{ -1,-1 }
        };
        std::vector<rowcol_t> maxPixelDists = {
            eastWestPixelDist, eastWestPixelDist, northSouthPixelDist, northSouthPixelDist,
            diagonalFillDist, diagonalFillDist, diagonalFillDist, diagonalFillDist
        };
        std::vector<coord_t> distMultipliers = {
            xres, xres, yres, yres,
            diagonal, diagonal, diagonal, diagonal
        };

        for (cell_t cell : CellIterator(destination)) {
            auto origV = source.atCellUnsafe(cell);
            if (origV.has_value() || destination.atCellUnsafe(cell).has_value()) {
                continue;
            }

            //the algorithm here to distinguish legitimately absent data from holes is:
            //in all 8 cardinal directions, look for data up to a certain distance away
            //if you find data or the edge of the raster in at least neighborsneeded directions,
            //then assign the value to be an inverse-distance-weighted mean of the closest value found in each direction


            csm_t numerator = 0;
            csm_t denominator = 0;

            int missesSoFar = 0;

            rowcol_t row = source.rowFromCellUnsafe(cell);
            rowcol_t col = source.colFromCellUnsafe(cell);

            for (size_t i = 0; i < directions.size(); ++i) {

                rowcol_t maxPixelDist = maxPixelDists[i];

                bool missed = true;

                for (rowcol_t d = 1; d <= maxPixelDist; ++d) {
                    rowcol_t thisRow = row + d * directions[i].rowDir;
                    rowcol_t thisCol = col + d * directions[i].colDir;
                    if (thisRow < 0 || thisCol < 0 || thisRow >= source.nrow() || thisCol >= source.ncol()) {
                        //in this case, we found the edge of the raster
                        //we don't have a value to contribute to the eventual mean, but we don't count it as a miss either
                        missed = false;
                        break;
                    }
                    auto v = source.atRCUnsafe(thisRow, thisCol);
                    if (!v.has_value()) {
                        continue;
                    }
                    missed = false;

                    csm_t inverseDist = 1.0 / (distMultipliers[i] * d);
                    numerator += inverseDist * v.value();
                    denominator += inverseDist;
                    break;
                }
                if (missed) {
                    missesSoFar++;
                    if (missesSoFar > maxMisses) {
                        break;
                    }
                }
            }
            if (missesSoFar > maxMisses) {
                continue;
            }

            auto v = destination.atCellUnsafe(cell);
            if (denominator != 0) {
                v.has_value() = true;
                v.value() = numerator / denominator;
            }
        }
    }
}