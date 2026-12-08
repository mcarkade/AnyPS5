#include <cfenv>

int ObserveFloatingEnvironment(const std::fenv_t*);

namespace std {
using ::ObserveFloatingEnvironment;
}

#define fesetenv ObserveFloatingEnvironment
