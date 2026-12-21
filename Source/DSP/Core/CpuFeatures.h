#pragma once

namespace zygote::reverb
{
/** True when the CPU and the operating system support AVX2 (asked once, then cached). */
[[nodiscard]] bool cpuHasAvx2() noexcept;
} // namespace zygote::reverb
