#include <boost/ut.hpp>

#include "Engine/Services/QuitRequest.hpp"

using namespace boost::ut;
using namespace metrov;

void run_quit_request_tests() {
    "a new QuitRequest is not requested"_test = [] {
        QuitRequest quit;
        expect(!quit.requested());
    };

    "request makes it requested"_test = [] {
        QuitRequest quit;
        quit.request();
        expect(quit.requested());
    };

    "request twice stays requested"_test = [] {
        QuitRequest quit;
        quit.request();
        quit.request();
        expect(quit.requested());
    };

    "clear forgets a request"_test = [] {
        QuitRequest quit;
        quit.request();
        quit.clear();
        expect(!quit.requested());
    };

    "clear without a request changes nothing"_test = [] {
        QuitRequest quit;
        quit.clear();
        expect(!quit.requested());
    };
}
