#include "base/base_tests.hpp"
#include "base/defer.hpp"
#include "support/check.hpp"

#include <stdexcept>
#include <string>

namespace {

void a_block_runs_when_its_scope_ends() {
    std::string order;
    {
        KESTREL_DEFER { order += "deferred"; };
        order += "body,";
    }
    KESTREL_CHECK(order == "body,deferred");
}

void several_blocks_run_last_one_first() {
    std::string order;
    {
        KESTREL_DEFER { order += "first"; };
        KESTREL_DEFER { order += "second,"; };
    }
    KESTREL_CHECK(order == "second,first");
}

int returns_early(std::string& order) {
    KESTREL_DEFER { order += "deferred"; };
    if (order.empty()) {
        return 1;
    }
    order += "not reached";
    return 2;
}

void a_block_runs_on_an_early_return() {
    std::string order;
    KESTREL_CHECK(returns_early(order) == 1);
    KESTREL_CHECK(order == "deferred");
}

void a_block_runs_when_an_exception_passes() {
    std::string order;
    try {
        KESTREL_DEFER { order += "deferred"; };
        throw std::runtime_error("stop");
    } catch (const std::runtime_error&) {
        order += ",caught";
    }
    KESTREL_CHECK(order == "deferred,caught");
}

} // namespace

void test_defer() {
    a_block_runs_when_its_scope_ends();
    several_blocks_run_last_one_first();
    a_block_runs_on_an_early_return();
    a_block_runs_when_an_exception_passes();
}
