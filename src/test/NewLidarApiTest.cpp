#include "test_pch.hpp"
#include "../LapisAlgos.hpp"
#include "ApiTestSupport.hpp"

namespace {
    using namespace lapis;

    CoordRef meterCrs() {
        CoordRef crs{"EPSG:26910"};
        crs.setZUnits(linearUnitPresets::meter);
        return crs;
    }
    std::unique_ptr<LidarStreamer> memorySource() {
        auto crs = meterCrs();
        std::vector<LasPoint> points{
            {1, 1, 1, 10, 1}, {2, 2, 2, 20, 1}, {3, 3, 3, 30, 2}, {4, 4, 4, 40, 1}
        };
        return std::make_unique<LidarStreamerMemory>(std::move(points), crs, Extent{0,5,0,5,crs});
    }
    std::vector<LasPoint> readAll(LidarStreamer& stream, size_t batchSize = 3) {
        std::vector<LasPoint> out;
        while (stream.hasMorePoints()) {
            auto before = stream.nPointsRemaining();
            auto batch = stream.getPoints(batchSize);
            out.insert(out.end(), batch.begin(), batch.end());
            if (stream.nPointsRemaining() >= before) {
                ADD_FAILURE() << "Stream did not consume any source points";
                break;
            }
        }
        return out;
    }
    std::filesystem::path lazFixture() {
        return std::filesystem::path(LAPISALGOSTESTFILES) / "testlaz14.laz";
    }
}

TEST(PredicateTest, ClassificationAndReturns) {
    LasPoint point{1,2,5,0,1};
    const ClassWhitelistFilter whitelist{{2, 255}};
    const ClassBlacklistFilter blacklist{{7, 9, 18, 255}};
    point.classification = 2;
    EXPECT_TRUE(whitelist(point));
    EXPECT_TRUE(blacklist(point));
    point.classification = 255;
    EXPECT_TRUE(whitelist(point));
    EXPECT_FALSE(blacklist(point));
    point.classification = 9;
    EXPECT_FALSE(whitelist(point));
    EXPECT_FALSE(blacklist(point));
    point.numberOfReturns = 2;
    EXPECT_TRUE(firstReturnFilter(point));
    EXPECT_FALSE(onlyReturnFilter(point));
    point.returnNumber = 2;
    EXPECT_FALSE(firstReturnFilter(point));
    point.numberOfReturns = 1;
    EXPECT_TRUE(onlyReturnFilter(point));
    EXPECT_TRUE(alwaysTrueFilter(point));
    EXPECT_FALSE(alwaysFalseFilter(point));
}

TEST(PredicateTest, BoundsAndShortCircuit) {
    LasPoint p{1,1,2,0,1};
    EXPECT_TRUE((MinMaxFilter{2,2})(p));
    EXPECT_FALSE((MinMaxFilter{3,4})(p));
    EXPECT_THROW((MinMaxFilter{4,3}), std::invalid_argument);
    EXPECT_THROW((MinMaxFilter{0,std::numeric_limits<double>::infinity()}), std::invalid_argument);
    EXPECT_THROW(MaxScanAngleFilter{0}, std::invalid_argument);
    EXPECT_THROW(MaxScanAngleFilter{std::numeric_limits<double>::quiet_NaN()}, std::invalid_argument);
    const double angle = std::abs(p.scanAngle());
    EXPECT_TRUE(MaxScanAngleFilter{angle + 1}(p));
    int calls = 0;
    auto second = [&calls](const LasPoint&) { ++calls; return true; };
    EXPECT_FALSE((CompositeFilter{alwaysFalseFilter, second})(p));
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE((CompositeFilter{alwaysTrueFilter, second})(p));
    EXPECT_EQ(calls, 1);
}

TEST(PredicateTest, SpatialPredicatesAndHole) {
    auto crs = meterCrs();
    Polygon polygon{Extent{0,10,0,10,crs}};
    polygon.addInnerRing({{3,3},{3,7},{7,7},{7,3},{3,3}});
    MultiPolygon mp;
    mp.setCrs(crs);
    mp.addPolygon(polygon);
    mp.addPolygon(Polygon{Extent{20,30,20,30,crs}});
    const ExtentFilter extent{Extent{0,10,0,10,crs}};
    const PolygonFilter poly{polygon};
    const MultiPolygonFilter multi{mp};
    LasPoint inside{1,1,0,0,1}, hole{5,5,0,0,1}, other{25,25,0,0,1}, outside{15,15,0,0,1};
    EXPECT_TRUE(extent(inside));
    EXPECT_TRUE(extent(hole));
    EXPECT_FALSE(extent(outside));
    EXPECT_TRUE(poly(inside));
    EXPECT_FALSE(poly(hole));
    EXPECT_FALSE(poly(other));
    EXPECT_TRUE(multi(inside));
    EXPECT_TRUE(multi(other));
    EXPECT_FALSE(multi(hole));
    EXPECT_FALSE(multi(outside));
}

TEST(LidarFilterTest, EmptyBatchDoesNotMeanExhausted) {
    auto stream = filterStreamer(memorySource(), MinMaxFilter{3,4});
    for (int cycle = 0; cycle < 2; ++cycle) {
        EXPECT_EQ(stream->nPoints(), 4u);
        EXPECT_TRUE(stream->getPoints(2).empty());
        EXPECT_TRUE(stream->hasMorePoints());
        EXPECT_EQ(stream->nPointsRemaining(), 2u);
        auto batch = stream->getPoints(2);
        ASSERT_EQ(batch.size(), 2u);
        EXPECT_EQ(batch[0].intensity, 30);
        EXPECT_EQ(batch[1].intensity, 40);
        EXPECT_FALSE(stream->hasMorePoints());
        EXPECT_TRUE(stream->getPoints(2).empty());
        stream->reset();
    }
    EXPECT_THROW(filterStreamer(nullptr, alwaysTrueFilter), std::invalid_argument);
}

TEST(LidarFilterTest, RejectAllAndAcceptAll) {
    auto all = filterStreamer(memorySource(), alwaysTrueFilter);
    auto none = filterStreamer(memorySource(), alwaysFalseFilter);
    EXPECT_EQ(readAll(*all).size(), 4u);
    EXPECT_TRUE(readAll(*none).empty());
    EXPECT_FALSE(none->hasMorePoints());
    none->reset();
    EXPECT_TRUE(none->hasMorePoints());
}

TEST(LidarPipelineTest, ReusableStagesAndOrder) {
    LidarPipeline empty;
    auto source = memorySource();
    auto* address = source.get();
    EXPECT_EQ(empty.apply(std::move(source)).get(), address);
    EXPECT_THROW(empty.apply(nullptr), std::invalid_argument);
    EXPECT_THROW(empty.addFactory({}), std::invalid_argument);

    LidarPipeline before, after;
    MinMaxFilter filter{2,3};
    before.add<LidarStreamerFilter>(filter)
        .add<LidarStreamerConvertZUnits>(linearUnitPresets::internationalFoot)
        .add<LidarStreamerDoNothing>();
    after.add<LidarStreamerConvertZUnits>(linearUnitPresets::internationalFoot)
        .add<LidarStreamerFilter>(filter);
    auto a = before.apply(memorySource());
    auto b = before.apply(memorySource());
    auto c = after.apply(memorySource());
    auto first = readAll(*a);
    auto second = readAll(*b);
    ASSERT_EQ(first.size(), 2u);
    ASSERT_EQ(second.size(), first.size());
    EXPECT_NEAR(first[0].z, 2.0 / 0.3048, 1e-9);
    EXPECT_NEAR(first[1].z, 3.0 / 0.3048, 1e-9);
    EXPECT_EQ(first[0].z, second[0].z);
    EXPECT_EQ(first[1].z, second[1].z);
    EXPECT_TRUE(readAll(*c).empty());
}

TEST(LidarPipelineTest, FactoryCanDiscardStream) {
    LidarPipeline pipeline;
    int calls = 0;
    pipeline.addFactory([&](std::unique_ptr<LidarStreamer> input) {
        ++calls;
        return input;
    }).addFactory([](std::unique_ptr<LidarStreamer>) {
        return std::unique_ptr<LidarStreamer>{};
    }).addFactory([&](std::unique_ptr<LidarStreamer> input) {
        ++calls;
        return input;
    });
    EXPECT_FALSE(pipeline.apply(memorySource()));
    EXPECT_EQ(calls, 1);
}

TEST(LidarPipelineTest, DefaultNoiseWaterWithheldFilter) {
    // Use the LAZ fixture to exercise the real scan-angle/withheld representation.
    LidarStreamerHardDrive raw{lazFixture().string()};
    auto points = readAll(raw, 64);
    ASSERT_FALSE(points.empty());
    std::vector<LasPoint> expected;
    for (const auto& p : points) {
        EXPECT_EQ(withheldFilter(p), !p.withheld());
        EXPECT_EQ(MaxScanAngleFilter{20}(p), std::abs(p.scanAngle()) <= 20);
        if (!p.withheld() && p.classification != 7 && p.classification != 9 && p.classification != 18) {
            expected.push_back(p);
        }
    }
    // Explicitly exercise each forbidden class, even if absent in the fixture.
    for (uint8_t cls : {uint8_t{7}, uint8_t{9}, uint8_t{18}}) {
        auto p = points.front();
        p.classification = cls;
        points.push_back(p);
    }
    LidarPipeline pipeline;
    pipeline.addNoiseWaterWithheldFilter();
    auto filtered = pipeline.apply(std::make_unique<LidarStreamerMemory>(points, raw.getCoordRef(), raw.getExtent()));
    auto actual = readAll(*filtered, 64);
    ASSERT_EQ(actual.size(), expected.size());
    for (size_t i = 0; i < actual.size(); ++i) {
        EXPECT_EQ(actual[i].x, expected[i].x);
        EXPECT_EQ(actual[i].y, expected[i].y);
        EXPECT_EQ(actual[i].z, expected[i].z);
        EXPECT_EQ(actual[i].classification, expected[i].classification);
    }
}

TEST(LidarUnitConversionTest, ValuesMetadataAndReset) {
    LidarStreamerConvertZUnits feet{memorySource(), linearUnitPresets::internationalFoot};
    EXPECT_TRUE(feet.getCoordRef().isConsistentHoriz(meterCrs()));
    EXPECT_TRUE(feet.getCoordRef().getZUnits().isConsistent(linearUnitPresets::internationalFoot));
    EXPECT_TRUE(feet.getExtent().crs().getZUnits().isConsistent(linearUnitPresets::internationalFoot));
    EXPECT_EQ(feet.getExtent().xmin(), 0);
    EXPECT_EQ(feet.getExtent().xmax(), 5);
    for (int cycle = 0; cycle < 2; ++cycle) {
        auto points = readAll(feet, 2);
        ASSERT_EQ(points.size(), 4u);
        for (size_t i = 0; i < points.size(); ++i) {
            EXPECT_NEAR(points[i].z, (i + 1) / 0.3048, 1e-9);
            EXPECT_EQ(points[i].x, i + 1);
            EXPECT_EQ(points[i].intensity, (i + 1) * 10);
        }
        feet.reset();
    }
    EXPECT_THROW((LidarStreamerConvertZUnits{nullptr, linearUnitPresets::meter}), std::invalid_argument);
}

TEST(LidarUnitConversionTest, IdentityDecoratorMustNotExposeImmutableMemory) {
    auto identity = std::make_unique<LidarStreamerConvertZUnits>(memorySource(), linearUnitPresets::meter);
    LidarStreamerConvertZUnits feet{std::move(identity), linearUnitPresets::internationalFoot};
    for (int cycle = 0; cycle < 2; ++cycle) {
        SCOPED_TRACE(cycle);
        auto batch = feet.getPoints(4);
        ASSERT_EQ(batch.size(), 4u);
        EXPECT_NEAR(batch[0].z, 1 / 0.3048, 1e-9);
        EXPECT_NEAR(batch[3].z, 4 / 0.3048, 1e-9);
        feet.reset();
    }
}

TEST(CompositeLidarBuilderTest, ReuseAndAoi) {
    LidarStreamerHardDrive raw{lazFixture().string()};
    const auto extent = raw.getExtent();
    const auto points = readAll(raw, 64);
    ASSERT_FALSE(points.empty());
    CompositeLidarBuilder builder;
    EXPECT_FALSE(builder.build());
    builder.addLidarFile(lazFixture());
    builder.addLidarFile(lazFixture());
    auto whole = builder.build();
    ASSERT_TRUE(whole);
    EXPECT_EQ(whole->nPoints(), 2 * points.size());
    EXPECT_EQ(readAll(*whole, 64).size(), 2 * points.size());
    const Extent aoi{extent.xmin(), (extent.xmin()+extent.xmax())/2, extent.ymin(), extent.ymax(), extent.crs()};
    const Extent outside{extent.xmax()+1000,extent.xmax()+2000,extent.ymax()+1000,extent.ymax()+2000,extent.crs()};
    EXPECT_FALSE(builder.build(outside));
    const Polygon polygon{aoi};
    MultiPolygon multi;
    multi.setCrs(aoi.crs());
    multi.addPolygon(polygon);
    size_t expected = 0, expectedPoly = 0;
    for (const auto& p : points) {
        if (aoi.contains(p.x,p.y)) ++expected;
        if (polygon.containsPoint(p.x,p.y)) ++expectedPoly;
    }
    auto clipped = builder.build(aoi);
    ASSERT_TRUE(clipped);
    EXPECT_EQ(readAll(*clipped,64).size(), expected * 2);
    auto poly = builder.build(polygon);
    ASSERT_TRUE(poly);
    EXPECT_EQ(readAll(*poly,64).size(), expectedPoly * 2);
    auto mp = builder.build(multi);
    ASSERT_TRUE(mp);
    EXPECT_EQ(readAll(*mp,64).size(), expectedPoly * 2);
    builder.setOutputCrs(CoordRef{"EPSG:4326"});
    EXPECT_THROW(builder.build(aoi), std::invalid_argument);
}

TEST(CompositeLidarBuilderTest, OverridesAndOutputUnits) {
    LidarStreamerHardDrive raw{lazFixture().string()};
    auto first = raw.getPoints(1);
    ASSERT_EQ(first.size(), 1u);
    const auto z = first[0].z;
    CompositeLidarBuilder builder;
    builder.addLidarFile(lazFixture()).setZUnits(linearUnitPresets::internationalFoot);
    builder.setCrsOverride(meterCrs());
    builder.setZUnitsOverride(linearUnitPresets::meter);
    builder.setOutputZUnits(linearUnitPresets::meter);
    auto stream = builder.build();
    ASSERT_TRUE(stream);
    EXPECT_TRUE(stream->getCoordRef().isConsistentHoriz(meterCrs()));
    EXPECT_TRUE(stream->getCoordRef().getZUnits().isConsistent(linearUnitPresets::meter));
    auto batch = stream->getPoints(1);
    ASSERT_EQ(batch.size(), 1u);
    EXPECT_NEAR(batch[0].z, z * 0.3048, 1e-6);
}

TEST(CompositeLidarBuilderTest, RecoverFromFileRemovedAfterRegistration) {
    lapis::test::TempDirectory temp;
    lapis::test::DiagnosticCapture diagnostics;
    const auto missing = temp.file("removed.laz");
    std::filesystem::copy_file(lazFixture(), missing);
    CompositeLidarBuilder builder;
    builder.addLidarFile(missing);
    builder.addLidarFile(lazFixture());
    std::filesystem::remove(missing);
    auto result = builder.build();
    ASSERT_TRUE(result);
    LidarStreamerHardDrive raw{lazFixture().string()};
    EXPECT_EQ(result->nPoints(), raw.nPoints());
    ASSERT_EQ(diagnostics.messages.size(), 1u);
    EXPECT_NE(diagnostics.messages[0].second.find("removed.laz"), std::string::npos);
    EXPECT_THROW(builder.addLidarFile(missing), InvalidLasFileException);
}

TEST(LidarStreamerTest, EmptyAndSnapshotOfPartiallyConsumedStream) {
    auto crs = meterCrs();
    LidarStreamerEmpty empty{crs, Extent{0,5,0,5,crs}};
    EXPECT_FALSE(empty.hasMorePoints());
    EXPECT_EQ(empty.nPoints(), 0u);
    EXPECT_EQ(empty.nPointsRemaining(), 0u);
    EXPECT_TRUE(empty.getPoints(10).empty());
    empty.reset();
    EXPECT_FALSE(empty.hasMorePoints());
    auto source = memorySource();
    source->getPoints(2);
    LidarStreamerMemory saved{std::move(source)};
    auto remaining = readAll(saved);
    ASSERT_EQ(remaining.size(), 2u);
    EXPECT_EQ(remaining[0].z, 3);
    EXPECT_EQ(remaining[1].z, 4);
    saved.reset();
    EXPECT_EQ(readAll(saved).size(), 2u);
}

TEST(CompositeLidarBuilderTest, AoiSelectsFilesBeforeOpeningThem) {
    lapis::test::TempDirectory temp;
    lapis::test::DiagnosticCapture diagnostics;
    const auto removed = temp.file("unrelated.laz");
    std::filesystem::copy_file(lazFixture(),removed);
    LidarStreamerHardDrive raw{lazFixture().string()};
    CompositeLidarBuilder builder;
    builder.addLidarFile(lazFixture());
    // The same numeric coordinates in another UTM zone are geographically
    // disjoint from the first file; the metadata override is intentional.
    builder.addLidarFile(removed).setCrs(CoordRef{ "EPSG:6339+5703" });
    std::filesystem::remove(removed);
    auto selected = builder.build(raw.getExtent());
    ASSERT_TRUE(selected);
    EXPECT_EQ(selected->nPoints(),raw.nPoints());
    EXPECT_TRUE(diagnostics.messages.empty());
}

TEST(CompositeLidarBuilderTest, AllRegisteredFilesLost) {
    lapis::test::TempDirectory temp;
    lapis::test::DiagnosticCapture diagnostics;
    const auto removed = temp.file("only.laz");
    std::filesystem::copy_file(lazFixture(),removed);
    CompositeLidarBuilder builder;
    builder.addLidarFile(removed);
    std::filesystem::remove(removed);
    EXPECT_FALSE(builder.build());
    ASSERT_EQ(diagnostics.messages.size(),1u);
    EXPECT_NE(diagnostics.messages[0].second.find("only.laz"),std::string::npos);
}

TEST(LidarPipelineTest, FixtureFirstReturns) {
    LidarPipeline pipeline;
    pipeline.add<LidarStreamerFilter>(firstReturnFilter);
    auto filtered = pipeline.apply(std::make_unique<LidarStreamerHardDrive>(lazFixture()));
    LidarStreamerMemory snapshot{std::move(filtered)};
    auto points = readAll(snapshot);
    EXPECT_EQ(points.size(),91u);
    for (const auto& point : points) EXPECT_EQ(point.returnNumber,1);
}

TEST(LidarPipelineTest, FileDemNormalizationAsFactoryStage) {
    const auto demFile = std::filesystem::path(LAPISALGOSTESTFILES) / "testlazground.img";
    DemRasterBuilder dems;
    dems.addRaster(demFile);
    const Alignment alignment{demFile.string()};
    const coord_t buffer = std::max(alignment.xres(),alignment.yres());
    LidarPipeline pipeline;
    pipeline.addFactory([&](std::unique_ptr<LidarStreamer> base) {
        auto dem = dems.build(bufferExtent(base->getExtent(),buffer),base->getCoordRef().getZUnits());
        return std::make_unique<NormalizeByRaster>(std::move(base),std::move(dem));
    });
    auto normalized = pipeline.apply(std::make_unique<LidarStreamerHardDrive>(lazFixture()));
    ASSERT_TRUE(normalized);
    auto points = readAll(*normalized);
    ASSERT_EQ(points.size(),93u);
    for (const auto& p : points) {
        EXPECT_GE(p.z,-1);
        EXPECT_LE(p.z,2);
    }
    normalized->reset();
    auto again = readAll(*normalized);
    ASSERT_EQ(again.size(),points.size());
    for (size_t i=0;i<points.size();++i) EXPECT_DOUBLE_EQ(again[i].z,points[i].z);
}
