#include "janecekvit/memory/cloneable.h"

#include "examples.h"

#include <iostream>
#include <memory>
#include <utility>
#include <vector>

using namespace janecekvit;

namespace
{
struct shape : memory::cloneable<shape>
{
	virtual double area() const = 0;
};

struct circle : memory::cloneable<circle, shape>
{
	double radius = 1.0;

	double area() const override
	{
		return 3.14159 * radius * radius;
	}
};

struct square : memory::cloneable<square, shape>
{
	double side = 1.0;

	double area() const override
	{
		return side * side;
	}
};
} // namespace

void examples::run_cloneable()
{
	auto round = std::make_unique<circle>();
	round->radius = 2.0;
	auto boxed = std::make_unique<square>();
	boxed->side = 3.0;

	std::vector<std::unique_ptr<shape>> drawing;
	drawing.push_back(std::move(round));
	drawing.push_back(std::move(boxed));

	std::vector<std::unique_ptr<shape>> copy;
	for (const auto& item : drawing)
		copy.push_back(item->clone());

	drawing.clear();
	for (const auto& item : copy)
		std::cout << "area of the copy: " << item->area() << '\n';
}
