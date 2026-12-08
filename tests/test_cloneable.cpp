#include "janecekvit/memory/cloneable.h"

#include <gtest/gtest.h>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct impl : public virtual memory::cloneable<impl>
{
	std::unique_ptr<impl> clone() const override
	{
		return std::make_unique<impl>(*this);
	}
};
} // namespace

class test_cloneable : public ::testing::Test
{
};

TEST_F(test_cloneable, TestCloneable)
{
	auto original = std::make_unique<impl>();
	auto copy = original->clone();
	ASSERT_NE(nullptr, copy.get());
	ASSERT_NE(original.get(), copy.get());
}

} // namespace framework_tests
