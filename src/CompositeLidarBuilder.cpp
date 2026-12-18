#include"CompositeLidarBuilder.hpp"
#include"LidarStreamerHardDrive.hpp"
#include"LidarStreamerComposite.hpp"
#include"LidarStreamerReproject.hpp"
#include"LidarStreamerFilter.hpp"
#include"Diagnostics.hpp"

namespace lapis {
    void CompositeLidarBuilder::setOutputCrs(const CoordRef& crs)
    {
        _outputCrs = crs;
    }
    void CompositeLidarBuilder::setOutputZUnits(const LinearUnit& zUnits)
    {
        _outputZUnits = zUnits;
    }
    void CompositeLidarBuilder::setCrsOverride(const CoordRef& crs)
    {
        _crsOverride = crs;
    }
    void CompositeLidarBuilder::setZUnitsOverride(const LinearUnit& zUnits)
    {
        _zUnitsOverride = zUnits;
    }
    CompositeLidarBuilder::LidarConfig& CompositeLidarBuilder::LidarConfig::setCrs(const CoordRef& crs)
    {
        _parent._lidarFiles[_index].crsOverride = crs;
        return *this;
    }
    CompositeLidarBuilder::LidarConfig& CompositeLidarBuilder::LidarConfig::setZUnits(const LinearUnit& zUnits)
    {
        _parent._lidarFiles[_index].zUnitsOverride = zUnits;
        return *this;
    }
    CompositeLidarBuilder::LidarConfig::LidarConfig(CompositeLidarBuilder& parent, size_t index)
        : _parent(parent), _index(index)
    {}
    CompositeLidarBuilder::LidarConfig CompositeLidarBuilder::addLidarFile(const std::filesystem::path& filePath)&
    {
        LidarFileInfo info;
        info.filePath = filePath;
        info.e = LasExtent{ filePath.string() };

        _lidarFiles.push_back(std::move(info));
        return LidarConfig(*this, _lidarFiles.size() - 1);
    }
    std::unique_ptr<LidarStreamer> CompositeLidarBuilder::build() const
    {
        if (!_lidarFiles.size()) {
            return nullptr;
        }
        std::vector<size_t> useFiles;
        useFiles.reserve(_lidarFiles.size());
        for (size_t i = 0; i < _lidarFiles.size(); ++i) {
            useFiles.push_back(i);
        }
        return _buildHelper(useFiles, nullptr, _getOutputCrs(_getCrsForFile(useFiles[0])));
    }
    std::unique_ptr<LidarStreamer> CompositeLidarBuilder::build(const Extent& e) const
    {
        if (_outputCrs && !_outputCrs->isConsistentHoriz(e.crs())) {
            throw std::invalid_argument("The extent must have the same crs as the output crs");
        }

        auto decorator = [e](std::unique_ptr<LidarStreamer> streamer) -> std::unique_ptr<LidarStreamer> {
            return filterStreamer(std::move(streamer), ExtentFilter{ e });
            };
        return _buildExtentHelper(e, decorator);
    }
    std::unique_ptr<LidarStreamer> CompositeLidarBuilder::build(const Polygon& p) const
    {
        if (_outputCrs && !_outputCrs->isConsistentHoriz(p.crs())) {
            throw std::invalid_argument("The polygon must have the same crs as the output crs");
        }

        auto decorator = [p](std::unique_ptr<LidarStreamer> streamer) -> std::unique_ptr<LidarStreamer> {
            return filterStreamer(std::move(streamer), PolygonFilter{ p });
            };
        return _buildExtentHelper(p.boundingBox(), decorator);
    }
    std::unique_ptr<LidarStreamer> CompositeLidarBuilder::build(const MultiPolygon& mp) const
    {
        if (_outputCrs && !_outputCrs->isConsistentHoriz(mp.crs())) {
            throw std::invalid_argument("The multipolygon must have the same crs as the output crs");
        }

        auto decorator = [mp](std::unique_ptr<LidarStreamer> streamer) -> std::unique_ptr<LidarStreamer> {
            return filterStreamer(std::move(streamer), MultiPolygonFilter{ mp });
            };
        return _buildExtentHelper(mp.boundingBox(), decorator);
    }
    std::unique_ptr<LidarStreamer> CompositeLidarBuilder::_buildExtentHelper(const Extent& e, DecoratorApplier decorator) const
    {
        std::vector<size_t> useFiles;
        for (size_t i = 0; i < _lidarFiles.size(); ++i) {
            Extent fileExtent = _lidarFiles[i].e;
            fileExtent.defineCRS(_getCrsForFile(i));

            Extent projE = projectExtentOuter(e, fileExtent.crs());
            if (projE.touches(fileExtent)) {
                useFiles.push_back(i);
            }
        }
        return _buildHelper(useFiles, decorator, _getOutputCrs(e.crs()));
    }
    std::unique_ptr<LidarStreamer> CompositeLidarBuilder::_buildHelper(
        const std::vector<size_t>& useFiles, DecoratorApplier decorator, const CoordRef& outputCrs) const
    {
        if (!useFiles.size()) {
            return nullptr;
        }

        std::unique_ptr<LidarStreamer> streamer;

        auto getReader = [&](size_t index) -> std::optional<LasReader> {
            const LidarFileInfo& fileInfo = _lidarFiles[index];
            std::optional<LasReader> reader;
            try {
                reader.emplace(fileInfo.filePath.string());
            }
            catch (const InvalidLasFileException& e) {
                std::string msg = "Failed to open file " + fileInfo.filePath.string() + ": " + e.what();
                emitLapisAlgosDiagnostic(DiagnosticLevel::Error, msg);
                return std::nullopt;
            }
            reader->defineCRS(_getCrsForFile(index));
            return reader;
            };

        if (useFiles.size() == 1) {
            std::optional<LasReader> readerOpt = getReader(useFiles[0]);
            if (!readerOpt) {
                return nullptr;
            }
            streamer = std::make_unique<LidarStreamerHardDrive>(std::move(*readerOpt));
            if (!outputCrs.isConsistent(streamer->getCoordRef())) {
                streamer = std::make_unique<LidarStreamerReproject>(std::move(streamer), outputCrs);
            }
        }
        else { //useFiles.size() >= 2

            std::unique_ptr<LidarStreamerComposite> composite = std::make_unique<LidarStreamerComposite>(outputCrs);
            size_t successfulStreams = 0;
            for (size_t index : useFiles) {
                std::optional<LasReader> readerOpt = getReader(index);
                if (!readerOpt) {
                    continue;
                }
                composite->addStream(std::make_unique<LidarStreamerHardDrive>(std::move(*readerOpt)));
                successfulStreams++;
            }
            if (successfulStreams == 0) {
                return nullptr;
            }
            streamer = std::move(composite);
        }
        return decorator ? decorator(std::move(streamer)) : std::move(streamer);
    }
    CoordRef CompositeLidarBuilder::_getCrsForFile(size_t i) const
    {
        const LidarFileInfo& fileInfo = _lidarFiles[i];
        CoordRef out;
        if (fileInfo.crsOverride) {
            out = *fileInfo.crsOverride;
        }
        else if (_crsOverride) {
            out = *_crsOverride;
        }
        else {
            out = fileInfo.e.crs();
        }

        if (fileInfo.zUnitsOverride) {
            out.setZUnits(*fileInfo.zUnitsOverride);
        }
        else if (_zUnitsOverride) {
            out.setZUnits(*_zUnitsOverride);
        }

        return out;
    }
    CoordRef CompositeLidarBuilder::_getOutputCrs(const CoordRef& alternate) const
    {
        CoordRef out;
        if (_outputCrs) {
            out = *_outputCrs;
        }
        else {
            out = alternate;
        }
        if (_outputZUnits) {
            out.setZUnits(*_outputZUnits);
        }
        return out;
    }
}