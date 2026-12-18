#pragma once
#ifndef COMPOSITE_LIDAR_BUILDER_HPP
#define COMPOSITE_LIDAR_BUILDER_HPP

#include"algos_pch.hpp"
#include"LidarStreamer.hpp"

namespace lapis {


    //This class is intended to streamline the process of providing a superset of lidar files
    //And getting a LidarStreamer which only covers the portion you actually need
    class CompositeLidarBuilder {
    public:

        CompositeLidarBuilder() = default;

        //Sets the desired output crs.
        //If this is not specified, the output crs depends on the overload of build() you call
        void setOutputCrs(const CoordRef& crs);

        //Sets the desired output z units.
        //If this is not specified, the output z units depend on the overload of build() you call
        void setOutputZUnits(const LinearUnit& zUnits);

        //If this is specified, the crs in the header of the lidar files will be ignored, and this crs will be used instead
        //This is a declaration that you believe the information in the headers to be incorrect
        void setCrsOverride(const CoordRef& crs);

        //If this is specified, the z units in the header of the lidar files will be ignored, and this z units will be used instead
        //The default is to use the vertical datum of the crs, or, if there is no vertical datum, to use the x/y units of the crs
        void setZUnitsOverride(const LinearUnit& zUnits);

        //A helper class to overide metadata for a specific file
        //This object should not be used after the CompositeLidarBuilder has been destroyed or moved
        class LidarConfig {
        public:
            friend class CompositeLidarBuilder;
            //overrides the crs of this file only
            LidarConfig& setCrs(const CoordRef& crs);
            //overrides the z units of this file only
            LidarConfig& setZUnits(const LinearUnit& zUnits);
        private:
            LidarConfig(CompositeLidarBuilder& parent, size_t index);
            CompositeLidarBuilder& _parent;
            size_t _index;
        };

        LidarConfig addLidarFile(const std::filesystem::path& filePath)&;

        //builds a LidarStreamer using every added file
        //returns nullptr if no files have been added
        //If the output CRS or units are not specified, the output CRS and units will be taken from the first file added
        //files that throw an exception when opened will be skipped, and if all files throw an exception, nullptr will be returned
        std::unique_ptr<LidarStreamer> build() const;
        //builds a LidarStreamer using only files which overlaps the extent
        //The extent must have the same horizontal crs as the output crs
        //returns nullptr if no files overlap the extent
        //If the output CRS or units are not specified, the output CRS and units will be taken from the provided extent
        //files that throw an exception when opened will be skipped, and if all relevant files throw an exception, nullptr will be returned
        std::unique_ptr<LidarStreamer> build(const Extent& e) const;
        //builds a LidarStreamer using only files which overlaps the polygon
        //The polygon must have the same horizontal crs as the output crs
        //will return nullptr if no files overlap the bounding box of the polygon,
        //but may return a LidarStreamer with no valid points if no points fall within the polygon
        //If the output CRS or units are not specified, the output CRS and units will be taken from the provided polygon
        //files that throw an exception when opened will be skipped, and if all relevant files throw an exception, nullptr will be returned
        std::unique_ptr<LidarStreamer> build(const Polygon& p) const;
        //builds a LidarStreamer using only files which overlaps the multipolygon
        //The multipolygon must have the same horizontal crs as the output crs
        //will return nullptr if no files overlap the bounding box of the multipolygon,
        //but may return a LidarStreamer with no valid points if no points fall within the multipolygon
        //If the output CRS or units are not specified, the output CRS and units will be taken from the provided multipolygon
        //files that throw an exception when opened will be skipped, and if all relevant files throw an exception, nullptr will be returned
        std::unique_ptr<LidarStreamer> build(const MultiPolygon& mp) const;

    private:
        struct LidarFileInfo {
            std::filesystem::path filePath;
            LasExtent e;
            std::optional<CoordRef> crsOverride;
            std::optional<LinearUnit> zUnitsOverride;
        };

        std::vector<LidarFileInfo> _lidarFiles;
        std::optional<CoordRef> _outputCrs;
        std::optional<LinearUnit> _outputZUnits;
        std::optional<CoordRef> _crsOverride;
        std::optional<LinearUnit> _zUnitsOverride;

        using DecoratorApplier = std::function<std::unique_ptr<LidarStreamer>(std::unique_ptr<LidarStreamer>)>;
        std::unique_ptr<LidarStreamer> _buildExtentHelper(const Extent& e, DecoratorApplier decorator) const;
        std::unique_ptr<LidarStreamer> _buildHelper(const std::vector<size_t>& useFiles,
            DecoratorApplier decorator, const CoordRef& outputCrs) const;

        CoordRef _getCrsForFile(size_t i) const;

        CoordRef _getOutputCrs(const CoordRef& alternate) const;
    };
}

#endif