#include "edgesentinel/unique_fd.hpp"

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include <gtest/gtest.h>

namespace {

TEST(UniqueFdTest, OwnsAndClosesDescriptor) {
    int descriptors[2]{};
    ASSERT_EQ(::pipe2(descriptors, O_CLOEXEC), 0);
    const int owned = descriptors[0];
    {
        edgesentinel::UniqueFd descriptor(owned);
        EXPECT_EQ(descriptor.get(), owned);
    }
    errno = 0;
    EXPECT_EQ(::fcntl(owned, F_GETFD), -1);
    EXPECT_EQ(errno, EBADF);
    ASSERT_EQ(::close(descriptors[1]), 0);
}

TEST(UniqueFdTest, MoveTransfersSingleOwnership) {
    int descriptors[2]{};
    ASSERT_EQ(::pipe2(descriptors, O_CLOEXEC), 0);
    edgesentinel::UniqueFd source(descriptors[0]);
    edgesentinel::UniqueFd destination(std::move(source));

    EXPECT_FALSE(source);
    EXPECT_EQ(destination.get(), descriptors[0]);
    destination.reset();
    errno = 0;
    EXPECT_EQ(::fcntl(descriptors[0], F_GETFD), -1);
    EXPECT_EQ(errno, EBADF);
    ASSERT_EQ(::close(descriptors[1]), 0);
}

TEST(UniqueFdTest, ReleaseRelinquishesOwnership) {
    int descriptors[2]{};
    ASSERT_EQ(::pipe2(descriptors, O_CLOEXEC), 0);
    edgesentinel::UniqueFd descriptor(descriptors[0]);
    EXPECT_EQ(descriptor.release(), descriptors[0]);
    EXPECT_FALSE(descriptor);
    EXPECT_NE(::fcntl(descriptors[0], F_GETFD), -1);
    ASSERT_EQ(::close(descriptors[0]), 0);
    ASSERT_EQ(::close(descriptors[1]), 0);
}

} // namespace
