#include "janecekvit/tracing/trace.h"

#include <string>

namespace framework_tests
{
void log_checked_format(janecekvit::tracing::trace<std::string>& trace)
{
#if defined(JANECEKVIT_TEST_BAD_FORMAT_COUNT)
	trace.info().log("{} {}", 1);
#elif defined(JANECEKVIT_TEST_BAD_FORMAT_SPEC)
	trace.info().log("{:d}", "text");
#else
	trace.info().log("{} {:d}", "text", 1);
#endif
}
} // namespace framework_tests
