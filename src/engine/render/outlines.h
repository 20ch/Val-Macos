// The shape of some letters, in straight lines.
#pragma once
#include <string>
#include <vector>

struct Pt { float x, y; };
using Outline = std::vector<Pt>;

struct Outlines {
    std::vector<Outline> shapes;
    float first = 0;  // width of the first letter
};
Outlines outlinesOf(const std::wstring& text);  // a thousand units tall, with y going down
