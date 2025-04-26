#pragma once

#include <functional>
#include <array>

using CurrentStepProvider = std::function<int()>;
using StepsProvider = std::function<std::array<float, 16>()>;

