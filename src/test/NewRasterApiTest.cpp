#include "test_pch.hpp"
#include "../LapisAlgos.hpp"
#include "ApiTestSupport.hpp"
#include <sstream>

namespace {
    using namespace lapis;
    CoordRef projectedCrs() {
        CoordRef crs{"EPSG:26910"};
        crs.setZUnits(linearUnitPresets::meter);
        return crs;
    }
    Raster<coord_t> constantRaster(const Alignment& a, coord_t height) {
        Raster<coord_t> r{a};
        for (cell_t cell : CellIterator(r)) {
            r[cell].value() = height;
            r[cell].has_value() = true;
        }
        return r;
    }
    void expectSameRaster(const Raster<coord_t>& expected, const Raster<coord_t>& actual) {
        ASSERT_TRUE(expected.isSameAlignment(actual));
        for (cell_t cell : CellIterator(expected)) {
            SCOPED_TRACE(cell);
            auto a = expected[cell];
            auto b = actual[cell];
            ASSERT_EQ(a.has_value(), b.has_value());
            if (a.has_value()) EXPECT_NEAR(a.value(), b.value(), 1e-9);
        }
    }
    class TestPlane : public GroundSurface {
    public:
        explicit TestPlane(CoordRef crs, LinearUnit zUnits)
            : _extent(0,4,0,4,crs), _units(zUnits) {}
        const CoordRef& crs() const override { return _extent.crs(); }
        const LinearUnit& zUnits() const override { return _units; }
        const Extent& extent() const override { return _extent; }
        std::optional<coord_t> elevation(coord_t x, coord_t y) const override {
            if (!_extent.contains(x,y) || x < 1) return std::nullopt;
            return x + 2*y;
        }
    private:
        Extent _extent;
        LinearUnit _units;
    };
}

TEST(DemRasterBuilderTest, FinestResolutionAndFallback) {
    auto crs = projectedCrs();
    const Alignment fineAlign{Extent{0,4,0,4,crs},4,4};
    const Alignment coarseAlign{Extent{0,4,0,4,crs},2,2};
    auto fine = constantRaster(fineAlign, 20);
    fine.atRC(1,1).has_value() = false;
    auto coarse = constantRaster(coarseAlign, 10);
    DemRasterBuilder builder;
    builder.addRaster(coarse);
    builder.addRaster(fine);
    builder.addRaster(constantRaster(fineAlign, 30));
    auto result = builder.build(fineAlign);
    ASSERT_TRUE(result.isSameAlignment(fineAlign));
    for (cell_t c : CellIterator(result)) {
        ASSERT_TRUE(result[c].has_value());
        // The equal-resolution raster fills the fine raster's hole before the coarse raster.
        EXPECT_EQ(result[c].value(), result.rowFromCell(c) == 1 && result.colFromCell(c) == 1 ? 30 : 20);
    }
    DemRasterBuilder fallback;
    fallback.addRaster(coarse);
    fallback.addRaster(fine);
    auto fallbackRaster = fallback.build(fineAlign);
    ASSERT_TRUE(fallbackRaster.atRC(1,1).has_value());
    EXPECT_DOUBLE_EQ(fallbackRaster.atRC(1,1).value(),10);
    auto derived = fallback.build(Extent{0.2,2.8,0.2,2.8,crs});
    EXPECT_EQ(derived.xres(),1);
    EXPECT_EQ(derived.yres(),1);
    EXPECT_EQ(derived.xmin(),0);
    EXPECT_EQ(derived.xmax(),3);
    EXPECT_EQ(derived.ymin(),0);
    EXPECT_EQ(derived.ymax(),3);
}

TEST(DemRasterBuilderTest, PartialCoverageAndExplicitAlignment) {
    auto crs = projectedCrs();
    const Alignment source{Extent{0,2,0,2,crs},2,2};
    const Alignment target{Extent{0,4,0,2,crs},4,8};
    DemRasterBuilder builder;
    EXPECT_THROW(builder.build(target), std::runtime_error);
    builder.addRaster(constantRaster(source, 42));
    auto result = builder.build(target);
    ASSERT_TRUE(result.isSameAlignment(target));
    ASSERT_TRUE(result.atXY(0.75,0.75).has_value());
    EXPECT_DOUBLE_EQ(result.atXY(0.75,0.75).value(),42);
    EXPECT_FALSE(result.atXY(3.75,0.75).has_value());
    EXPECT_THROW(builder.build(Extent{20,21,20,21,crs}), std::runtime_error);
}

TEST(DemRasterBuilderTest, RegistrationOverridesAreForFutureRasters) {
    auto crs = projectedCrs();
    auto wrong = CoordRef{"EPSG:26911"};
    const Alignment left{Extent{0,2,0,2,crs},2,2};
    const Alignment rightWrong{Extent{2,4,0,2,wrong},2,2};
    const Alignment target{Extent{0,4,0,2,crs},2,4};
    DemRasterBuilder builder;
    builder.addRaster(constantRaster(left, 10));
    builder.setCrsOverride(wrong);
    builder.setZUnitsOverride(linearUnitPresets::internationalFoot);
    // Setting the CRS after overriding Z must preserve the manually specified Z units.
    builder.addRaster(constantRaster(rightWrong, 10)).setCrs(crs);
    builder.clearCrsOverride();
    builder.clearZUnitsOverride();
    auto result = builder.build(target, linearUnitPresets::meter);
    ASSERT_TRUE(result.atXY(0.5,0.5).has_value());
    ASSERT_TRUE(result.atXY(2.5,0.5).has_value());
    EXPECT_DOUBLE_EQ(result.atXY(0.5,0.5).value(),10);
    EXPECT_NEAR(result.atXY(2.5,0.5).value(),3.048,1e-9);
    EXPECT_TRUE(result.crs().getZUnits().isConsistent(linearUnitPresets::meter));
    auto feet = builder.build(target, linearUnitPresets::internationalFoot);
    ASSERT_TRUE(feet.atXY(0.5,0.5).has_value());
    EXPECT_NEAR(feet.atXY(0.5,0.5).value(),10 / 0.3048,1e-9);
    EXPECT_TRUE(feet.crs().getZUnits().isConsistent(linearUnitPresets::internationalFoot));
}

TEST(DemRasterBuilderTest, ReprojectionAndDiskRecovery) {
    using namespace lapis::test;
    auto crs = projectedCrs();
    const Alignment a{Extent{500000,500004,4500000,4500004,crs},4,4};
    auto raster = constantRaster(a, 17);
    auto reprojected = transformRaster(raster, CoordRef{"EPSG:26911"}, ExtractMethod::bilinear);
    DemRasterBuilder reprojection;
    reprojection.addRaster(std::move(reprojected));
    auto result = reprojection.build(a);
    ASSERT_TRUE(result.atRC(1,1).has_value());
    EXPECT_NEAR(result.atRC(1,1).value(),17,1e-6);

    TempDirectory temp;
    DiagnosticCapture diagnostics;
    const auto good = temp.file("good.tif");
    const auto removed = temp.file("removed.tif");
    raster.writeRaster(good.string());
    raster.writeRaster(removed.string());
    DemRasterBuilder disk;
    disk.addRaster(removed);
    disk.addRaster(good, a);
    std::filesystem::remove(removed);
    auto recovered = disk.build(a);
    expectSameRaster(raster,recovered);
    ASSERT_EQ(diagnostics.messages.size(),1u);
    EXPECT_NE(diagnostics.messages[0].second.find("removed.tif"),std::string::npos);
    EXPECT_THROW(disk.addRaster(removed), InvalidRasterFileException);
}

TEST(GroundSurfaceTest, RasterOwnershipAndSampling) {
    auto crs = projectedCrs();
    const Alignment a{Extent{0,4,0,4,crs},4,4};
    auto raster = constantRaster(a, 0);
    for (cell_t c : CellIterator(raster)) {
        raster[c].value() = raster.xFromCell(c) + 2*raster.yFromCell(c);
    }
    GroundSurfaceRaster copy{raster, linearUnitPresets::internationalFoot};
    auto owned = std::make_shared<const Raster<coord_t>>(raster);
    GroundSurfaceRaster shared{owned, linearUnitPresets::meter};
    GroundSurfaceRaster moved{std::move(raster), linearUnitPresets::meter};
    owned.reset();
    for (const GroundSurface* surface : {static_cast<const GroundSurface*>(&copy),
         static_cast<const GroundSurface*>(&shared), static_cast<const GroundSurface*>(&moved)}) {
        EXPECT_TRUE(surface->crs().isConsistentHoriz(crs));
        EXPECT_EQ(surface->extent().xmax(),4);
        auto value = surface->elevation(2,2);
        ASSERT_TRUE(value.has_value());
        EXPECT_NEAR(*value,6,1e-9);
        EXPECT_FALSE(surface->elevation(-1,-1).has_value());
    }
    EXPECT_TRUE(copy.zUnits().isConsistent(linearUnitPresets::internationalFoot));
    EXPECT_THROW((GroundSurfaceRaster{std::shared_ptr<const Raster<coord_t>>{}, linearUnitPresets::meter}), std::invalid_argument);
    auto empty = Raster<coord_t>{a};
    GroundSurfaceRaster emptySurface{std::move(empty), linearUnitPresets::meter};
    EXPECT_FALSE(emptySurface.elevation(2,2).has_value());
}

TEST(GroundSurfaceTest, CustomSurfaceNormalizationAndConversion) {
    auto crs = projectedCrs();
    auto makeSource = [&]() {
        return std::make_unique<LidarStreamerMemory>(
            std::vector<LasPoint>{{0.5,1,10,1,1},{2,2,10,2,2},{3,1,20,3,1},{5,5,10,4,1}},
            crs,Extent{0,5,0,5,crs});
    };
    auto surface = std::make_shared<TestPlane>(crs,linearUnitPresets::internationalFoot);
    NormalizeByGroundSurface normalized{makeSource(),surface};
    EXPECT_TRUE(normalized.getCoordRef().isConsistent(crs));
    EXPECT_EQ(normalized.nPoints(),4u);
    for (int cycle=0; cycle<2; ++cycle) {
        auto batch = normalized.getPoints(4);
        ASSERT_EQ(batch.size(),2u);
        EXPECT_EQ(batch[0].intensity,2);
        EXPECT_EQ(batch[0].returnNumber,2);
        EXPECT_NEAR(batch[0].z,10-6*0.3048,1e-9);
        EXPECT_EQ(batch[1].intensity,3);
        EXPECT_NEAR(batch[1].z,20-5*0.3048,1e-9);
        EXPECT_FALSE(normalized.hasMorePoints());
        normalized.reset();
    }
    EXPECT_THROW((NormalizeByGroundSurface{nullptr,surface}),std::invalid_argument);
    EXPECT_THROW((NormalizeByGroundSurface{makeSource(),nullptr}),std::invalid_argument);
    auto wrongSurface = std::make_shared<TestPlane>(CoordRef{"EPSG:26911"},linearUnitPresets::meter);
    EXPECT_THROW((NormalizeByGroundSurface{makeSource(),wrongSurface}),std::invalid_argument);
}

TEST(CsmAlgorithmTest, RepeatedIndependentBuildsAndFootprint) {
    const Alignment a{Extent{0,4,0,4},4,4};
    const std::vector<LasPoint> points{{0.2,1.5,5,0,1},{0.3,1.5,9,0,1},{3.5,3.5,2,0,1}};
    auto algorithm = CsmAlgorithm::maxHeight(0.8);
    auto maker = algorithm.build(a);
    CsmMaxHeight direct{a,0.8};
    maker->addPoints(points);
    direct.addPoints(points);
    auto actual = maker->finish();
    auto expected = direct.finish();
    expectSameRaster(expected,actual);
    EXPECT_LT(actual.xmin(),a.xmin());
    ASSERT_TRUE(actual.atXY(0.2,1.5).has_value());
    EXPECT_DOUBLE_EQ(actual.atXY(0.2,1.5).value(),9);
    auto other = algorithm.build(a);
    auto empty = other->finish();
    for (cell_t cell : CellIterator(empty)) EXPECT_FALSE(empty[cell].has_value());

    int calls=0;
    CsmAlgorithm custom{[&](const Alignment& alignment) {
        ++calls;
        return std::make_unique<CsmMaxHeight>(alignment);
    }};
    auto first = custom.build(a);
    const Alignment b{Extent{10,14,10,14},4,4};
    auto second = custom.build(b);
    EXPECT_EQ(calls,2);
    EXPECT_TRUE(first->finish().isSameAlignment(a));
    EXPECT_TRUE(second->finish().isSameAlignment(b));
    EXPECT_THROW(CsmAlgorithm{CsmAlgorithm::Factory{}},std::invalid_argument);
}

TEST(CsmPipelineTest, StageOrderReuseAndIdentity) {
    const Alignment a{Extent{0,3,0,3},3,3};
    auto input = constantRaster(a,2);
    input.atRC(1,1).has_value()=false;
    auto add = [](Raster<csm_t> r) {
        for (cell_t c : CellIterator(r)) if (r[c].has_value()) r[c].value() += 1;
        return r;
    };
    auto multiply = [](Raster<csm_t> r) {
        for (cell_t c : CellIterator(r)) if (r[c].has_value()) r[c].value() *= 3;
        return r;
    };
    CsmPipeline identity, pipeline, reverse;
    expectSameRaster(input,identity(input));
    pipeline.add(add).add(multiply);
    reverse.add(multiply).add(add);
    auto p = pipeline.apply(input);
    auto q = reverse(input);
    EXPECT_DOUBLE_EQ(p.atRC(0,0).value(),9);
    EXPECT_DOUBLE_EQ(q.atRC(0,0).value(),7);
    EXPECT_FALSE(p.atRC(1,1).has_value());
    EXPECT_DOUBLE_EQ(input.atRC(0,0).value(),2);
    expectSameRaster(p,pipeline.apply(input));
    EXPECT_THROW(pipeline.add({}),std::invalid_argument);
}

TEST(CsmPipelineTest, WithFillUsesOriginalValuesAcrossMultipleStages) {
    const Alignment a{Extent{0,5,0,5},5,5};
    auto source = constantRaster(a,5);
    source.atRC(2,2).has_value()=false;
    source.atRC(2,3).has_value()=false;
    CsmPipeline processor;
    processor.add([](Raster<csm_t> r) {
        for (cell_t c : CellIterator(r)) if (r[c].has_value()) r[c].value()*=2;
        r.atRC(1,1).has_value()=false; // a deliberately introduced hole
        r.atRC(2,3)=std::optional<csm_t>{99}; // a hole deliberately filled by the processor
        return r;
    }).add([](Raster<csm_t> r) {
        for (cell_t c : CellIterator(r)) if (r[c].has_value()) r[c].value()+=1;
        return r;
    });
    auto result = withFill(processor,CsmFiller{1,2})(source);
    ASSERT_TRUE(result.atRC(2,2).has_value());
    EXPECT_DOUBLE_EQ(result.atRC(2,2).value(),5);
    EXPECT_DOUBLE_EQ(result.atRC(0,0).value(),11);
    EXPECT_DOUBLE_EQ(result.atRC(2,3).value(),100);
    EXPECT_FALSE(result.atRC(1,1).has_value());
    EXPECT_FALSE(source.atRC(2,2).has_value());
    EXPECT_DOUBLE_EQ(source.atRC(0,0).value(),5);
}

TEST(CsmFillerTest, InvalidParametersAndAlignment) {
    EXPECT_THROW((CsmFiller{-1,1}),std::invalid_argument);
    EXPECT_THROW((CsmFiller{9,1}),std::invalid_argument);
    EXPECT_THROW((CsmFiller{1,-1}),std::invalid_argument);
    EXPECT_THROW((CsmFiller{1,std::numeric_limits<double>::infinity()}),std::invalid_argument);
    EXPECT_THROW(CsmSmoother{0},std::invalid_argument);
    EXPECT_THROW(CsmSmoother{2},std::invalid_argument);
    const Alignment a{Extent{0,3,0,3},3,3};
    const Alignment b{Extent{0,4,0,4},4,4};
    auto source = constantRaster(a,5);
    auto destination = constantRaster(b,5);
    CsmFiller filler{1,1};
    EXPECT_THROW(filler.fillHolesFrom(source,source),std::invalid_argument);
    EXPECT_THROW(filler.fillHolesFrom(source,destination),AlignmentMismatchException);
}

TEST(CsmMosaicerTest, EmptyInvalidAlignedAndDiskRecovery) {
    using namespace lapis::test;
    auto crs = projectedCrs();
    const Alignment a{Extent{0,4,0,4,crs},4,4};
    const Alignment b{Extent{0,4,0,4,crs},8,8};
    const auto merge = [](csm_t x,csm_t y){return std::max(x,y);};
    CsmMosaicer mosaic;
    auto empty = mosaic.mosaic(a,merge);
    for (cell_t c : CellIterator(empty)) EXPECT_FALSE(empty[c].has_value());
    EXPECT_THROW(mosaic.mosaic(a,{}),std::invalid_argument);
    EXPECT_THROW(mosaic.mosaicAligned(a,{}),std::invalid_argument);
    mosaic.addRaster(constantRaster(b,8));
    EXPECT_THROW(mosaic.mosaicAligned(a,merge),AlignmentMismatchException);
    auto resampled = mosaic.mosaic(a,merge);
    ASSERT_TRUE(resampled.atRC(1,1).has_value());
    EXPECT_DOUBLE_EQ(resampled.atRC(1,1).value(),8);

    TempDirectory temp;
    DiagnosticCapture diagnostics;
    const auto removed = temp.file("removed.tif");
    const auto good = temp.file("good.tif");
    auto raster = constantRaster(a,4);
    raster.writeRaster(removed.string());
    raster.writeRaster(good.string());
    CsmMosaicer disk;
    disk.addRaster(removed);
    disk.addRaster(good,a);
    expectSameRaster(raster,disk.mosaicAligned(a,merge));
    std::filesystem::remove(removed);
    expectSameRaster(raster,disk.mosaic(a,merge));
    ASSERT_EQ(diagnostics.messages.size(),1u);
    EXPECT_NE(diagnostics.messages[0].second.find("removed.tif"),std::string::npos);
    EXPECT_THROW(disk.addRaster(removed),InvalidRasterFileException);
}

TEST(DiagnosticsTest, CallbackSeverityAndMessage) {
    lapis::test::DiagnosticCapture capture;
    emitLapisAlgosDiagnostic(DiagnosticLevel::Warning,"warning text");
    emitLapisAlgosDiagnostic(DiagnosticLevel::Error,"error text");
    ASSERT_EQ(capture.messages.size(),2u);
    EXPECT_EQ(capture.messages[0].first,DiagnosticLevel::Warning);
    EXPECT_EQ(capture.messages[0].second,"warning text");
    EXPECT_EQ(capture.messages[1].first,DiagnosticLevel::Error);
    EXPECT_EQ(capture.messages[1].second,"error text");
}

TEST(CsmFillerTest, FillingDoesNotPropagateIntoNewNeighbors) {
    const Alignment a{Extent{0,5,0,5},5,5};
    Raster<csm_t> sparse{a};
    sparse.atRC(2,2)=std::optional<csm_t>{8};
    auto filled = CsmFiller{1,10}(sparse);
    ASSERT_TRUE(filled.atRC(2,1).has_value());
    EXPECT_DOUBLE_EQ(filled.atRC(2,1).value(),8);
    // No original value lies on any of the eight search rays from this cell.
    // A newly filled adjacent cell must not become a source.
    EXPECT_FALSE(filled.atRC(1,0).has_value());
    EXPECT_FALSE(sparse.atRC(2,1).has_value());
}

TEST(CsmMosaicerTest, NoImplicitConversionOfRasterValues) {
    auto crs = projectedCrs();
    const Alignment a{Extent{0,4,0,4,crs},4,4};
    auto source = constantRaster(a,10);
    source.setZUnits(linearUnitPresets::internationalFoot);
    CsmMosaicer mosaic;
    mosaic.addRaster(std::move(source));
    auto out = mosaic.mosaic(a,[](csm_t x,csm_t y){return std::max(x,y);});
    ASSERT_TRUE(out.atRC(1,1).has_value());
    EXPECT_DOUBLE_EQ(out.atRC(1,1).value(),10);
}

TEST(CsmMosaicerTest, AlignedMosaicRecoversFromMissingFile) {
    using namespace lapis::test;
    const Alignment a{Extent{0,4,0,4,projectedCrs()},4,4};
    TempDirectory temp;
    DiagnosticCapture diagnostics;
    auto removed = temp.file("removed-aligned.tif");
    auto raster = constantRaster(a,4);
    raster.writeRaster(removed.string());
    CsmMosaicer mosaic;
    mosaic.addRaster(removed,a);
    mosaic.addRaster(raster);
    std::filesystem::remove(removed);
    expectSameRaster(raster,mosaic.mosaicAligned(a,[](csm_t x,csm_t y){return std::max(x,y);}));
    ASSERT_EQ(diagnostics.messages.size(),1u);
    EXPECT_NE(diagnostics.messages[0].second.find("removed-aligned.tif"),std::string::npos);
}

TEST(DiagnosticsTest, DefaultSinkWritesToStderr) {
    // DiagnosticCapture restores the same behavior after each test that installs
    // a callback, so this remains valid even when the test order is shuffled.
    std::ostringstream output;
    struct RestoreBuffer {
        std::streambuf* original;
        ~RestoreBuffer() { std::cerr.rdbuf(original); }
    };
    {
        RestoreBuffer restore{std::cerr.rdbuf(output.rdbuf())};
        emitLapisAlgosDiagnostic(DiagnosticLevel::Warning,"default warning");
        emitLapisAlgosDiagnostic(DiagnosticLevel::Error,"default error");
    }
    EXPECT_NE(output.str().find("lapisalgos warning: default warning"),std::string::npos);
    EXPECT_NE(output.str().find("lapisalgos error: default error"),std::string::npos);
}
