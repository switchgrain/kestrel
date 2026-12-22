#include "app/run.hpp"

#include <string_view>
#include <vector>

int main(int argument_count, char** argument_values) {
    // The first item is the program's name.
    std::vector<std::string_view> arguments;
    for (int index = 1; index < argument_count; index += 1) {
        arguments.emplace_back(argument_values[index]);
    }
    return kestrel::app::run(arguments);
}
