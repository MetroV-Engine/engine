#include <boost/ut.hpp>

#include <string>

#include "Platform/Sdl/BasePath.hpp"

using namespace boost::ut;

void run_base_path_tests()
{
    "base path: relative path is appended to the executable directory"_test = [] {
        const std::string path = tools::pathNextToExecutable("assets/x.png");
        expect(path.size() > std::string("assets/x.png").size());
        expect(path.ends_with("assets/x.png"));
    };
}
