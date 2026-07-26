#include <gtest/gtest.h>

#include "matching_engine/fixed_id_index.h"

using matching_engine::detail::FixedIdIndex;

TEST(FixedIdIndexTest, DeletionPreservesCollidingProbeChain) {
  FixedIdIndex index(4);
  ASSERT_TRUE(index.insert(1, 10));
  ASSERT_TRUE(index.insert(11, 20));
  ASSERT_TRUE(index.insert(16, 30));
  ASSERT_TRUE(index.insert(23, 40));

  ASSERT_TRUE(index.erase(1));
  EXPECT_EQ(index.find(11), 20U);
  EXPECT_EQ(index.find(16), 30U);
  EXPECT_EQ(index.find(23), 40U);
  EXPECT_FALSE(index.insert(11, 99));

  ASSERT_TRUE(index.erase(11));
  EXPECT_EQ(index.find(16), 30U);
  EXPECT_EQ(index.find(23), 40U);
  EXPECT_EQ(index.find(1), std::nullopt);
  EXPECT_EQ(index.find(11), std::nullopt);
}

TEST(FixedIdIndexTest, RejectsDuplicateAndFullTable) {
  FixedIdIndex index(2);
  EXPECT_TRUE(index.insert(1, 1));
  EXPECT_FALSE(index.insert(1, 9));
  EXPECT_TRUE(index.insert(2, 2));
  EXPECT_FALSE(index.insert(3, 3));
}

TEST(FixedIdIndexTest, ReportsSizeAndCapacityAcrossMutations) {
  FixedIdIndex index(2);
  EXPECT_EQ(index.size(), 0U);
  EXPECT_EQ(index.capacity(), 2U);

  ASSERT_TRUE(index.insert(1, 10));
  EXPECT_EQ(index.size(), 1U);
  EXPECT_EQ(index.find(1), 10U);

  EXPECT_TRUE(index.erase(1));
  EXPECT_EQ(index.size(), 0U);
  EXPECT_EQ(index.find(1), std::nullopt);
  EXPECT_FALSE(index.erase(1));
}

TEST(FixedIdIndexTest, RepeatedChurnAcceptsFreshIdsWithoutGrowingStorage) {
  FixedIdIndex index(8);

  for (std::uint64_t id = 1; id <= 100'000; ++id) {
    ASSERT_TRUE(index.insert(id, static_cast<std::uint32_t>(id)))
        << "id=" << id;
    EXPECT_EQ(index.find(id), static_cast<std::uint32_t>(id));
    ASSERT_TRUE(index.erase(id)) << "id=" << id;
    EXPECT_EQ(index.size(), 0U);
    EXPECT_EQ(index.find(id), std::nullopt);
  }

  EXPECT_EQ(index.capacity(), 8U);
  EXPECT_TRUE(index.insert(200'001, 7));
  EXPECT_EQ(index.find(200'001), 7U);
}
