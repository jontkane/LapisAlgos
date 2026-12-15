#include <LapisGis.hpp>
#include <gtest/gtest.h>

int main(int argc, char** argv)
{
    lapis::lapisGisInit();

    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}