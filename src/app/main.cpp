// The Kestrel executable. At this stage it logs its version and how it was built. The app_smoke
// test checks that it starts and exits with success.

#include "base/log.hpp"

int main() {
    kestrel::log::info("Kestrel {} (C++ {}, MSVC {})", KESTREL_VERSION, __cplusplus, _MSC_FULL_VER);
    return 0;
}
