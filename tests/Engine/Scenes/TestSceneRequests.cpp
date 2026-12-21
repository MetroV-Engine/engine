#include <boost/ut.hpp>

#include <vector>

#include "Engine/Scenes/SceneRequests.hpp"

using namespace boost::ut;
using namespace metrov;

namespace {
    using Kind = SceneRequests::Kind;
    using Request = SceneRequests::Request;
    using Requests = std::vector<Request>;
}

void run_scene_requests_tests() {
    "a new list has no request"_test = [] {
        SceneRequests requests;
        expect(requests.empty());
        expect(requests.size() == 0_ul);
        expect(requests.pending().empty());
    };

    "each request is kept with its kind and id, in the order it was made"_test = [] {
        SceneRequests requests;
        requests.push("menu");
        requests.pop();
        requests.replaceWith("level2");
        requests.popAll();

        expect(!requests.empty());
        expect(requests.size() == 4_ul);
        expect(requests.pending() == Requests{{Kind::Push, "menu"}, {Kind::Pop, ""}, {Kind::ReplaceWith, "level2"},
                                              {Kind::PopAll, ""}});
    };

    "the same request may be made twice"_test = [] {
        SceneRequests requests;
        requests.pop();
        requests.pop();
        expect(requests.pending() == Requests{{Kind::Pop, ""}, {Kind::Pop, ""}});
    };

    "an empty id is kept as it is: the engine reports it when it applies it"_test = [] {
        SceneRequests requests;
        requests.push("");
        expect(requests.pending() == Requests{{Kind::Push, ""}});
    };

    "take hands over every request, oldest first, and empties the list"_test = [] {
        SceneRequests requests;
        requests.push("a");
        requests.replaceWith("b");

        const Requests taken = requests.take();

        expect(taken == Requests{{Kind::Push, "a"}, {Kind::ReplaceWith, "b"}});
        expect(requests.empty());
    };

    "a request made after take is kept for the next take"_test = [] {
        SceneRequests requests;
        requests.push("a");
        (void)requests.take();
        requests.pop();
        const Requests taken = requests.take();
        expect(taken == Requests{{Kind::Pop, ""}});
    };

    "take on an empty list gives nothing"_test = [] {
        SceneRequests requests;
        expect(requests.take().empty());
    };

    "cancel drops the requests not applied yet"_test = [] {
        SceneRequests requests;
        requests.push("a");
        requests.popAll();
        requests.cancel();
        expect(requests.empty());
        expect(requests.take().empty());
    };

    "cancel on an empty list does nothing"_test = [] {
        SceneRequests requests;
        requests.cancel();
        expect(requests.empty());
    };

    "two requests are equal when their kind and id are"_test = [] {
        expect(Request{Kind::Push, "a"} == Request{Kind::Push, "a"});
        expect(!(Request{Kind::Push, "a"} == Request{Kind::ReplaceWith, "a"}));
        expect(!(Request{Kind::Push, "a"} == Request{Kind::Push, "b"}));
    };

    "a SceneRequestFailed carries the request that failed"_test = [] {
        const SceneRequestFailed failed{{Kind::ReplaceWith, "nope"}};
        expect(failed.request.kind == Kind::ReplaceWith);
        expect(failed.request.id == "nope");
    };
}
