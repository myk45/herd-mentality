#pragma once

// Compile-time platform switches.
#if defined(__ANDROID__)
#define HM_PLATFORM_ANDROID 1
#define HM_GLES 1
#else
#define HM_PLATFORM_DESKTOP 1
#endif

namespace hm::platform {

#if defined(HM_PLATFORM_ANDROID)
inline constexpr bool kMobile = true;
#else
inline constexpr bool kMobile = false;
#endif

}  // namespace hm::platform
