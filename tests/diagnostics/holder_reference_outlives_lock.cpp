#include "janecekvit/synchronization/concurrent.h"

#include <vector>

int main()
{
	janecekvit::synchronization::concurrent::resource_owner<std::vector<int>> owner;
	const std::vector<int>& unlocked = owner.concurrent();
	return static_cast<int>(unlocked.size());
}
