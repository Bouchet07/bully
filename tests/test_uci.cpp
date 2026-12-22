#include "uci.hpp"

#include <gtest/gtest.h>

TEST(UciSmokeTest, EngineBannerContainsMetadata) {
    EXPECT_EQ(bully::engine_banner(), "Bully 0.1.0 by Diego Bouchet");
}
