#include <boost/ut.hpp>

#include <string>
#include <vector>

#include "Engine/Events/Events.hpp"

using namespace boost::ut;
using namespace metrov;

namespace {
    struct Hit {
        int damage = 0;
    };

    // The damages of a read, in order.
    std::vector<int> damages(const EventRange<Hit>& range) {
        std::vector<int> out;
        for (const Hit& hit : range)
            out.push_back(hit.damage);
        return out;
    }
}

void run_events_tests() {
    // ---- Events: send, size, ids

    "a new queue is empty"_test = [] {
        Events<Hit> events;
        expect(events.empty());
        expect(events.size() == 0_ul);
        expect(events.firstId() == 0_ul);
        expect(events.nextId() == 0_ul);
    };

    "send keeps the events in order and gives them consecutive ids"_test = [] {
        Events<Hit> events;
        events.send({1});
        events.send({2});
        expect(events.size() == 2_ul);
        expect(events.nextId() == 2_ul);
        expect(events.byId(0).damage == 1);
        expect(events.byId(1).damage == 2);
    };

    "any copyable type is an event, even an empty one"_test = [] {
        struct Ping {};
        Events<Ping> pings;
        pings.send({});
        Events<std::string> texts;
        texts.send("hello");
        expect(pings.size() == 1_ul);
        expect(texts.byId(0) == "hello");
    };

    // ---- Events: update (lifetime)

    "an event survives one update and is dropped at the second"_test = [] {
        Events<Hit> events;
        events.send({1});
        events.update();
        expect(events.size() == 1_ul);
        events.update();
        expect(events.empty());
        expect(events.firstId() == 1_ul);
        expect(events.nextId() == 1_ul);
    };

    "update drops only the events sent before the previous update"_test = [] {
        Events<Hit> events;
        events.send({1});
        events.update();
        events.send({2});
        events.update();
        expect(events.size() == 1_ul);
        expect(events.byId(events.firstId()).damage == 2);
    };

    "update on an empty queue changes nothing"_test = [] {
        Events<Hit> events;
        events.update();
        events.update();
        expect(events.empty());
        expect(events.nextId() == 0_ul);
    };

    "clear drops every event and keeps the ids going"_test = [] {
        Events<Hit> events;
        events.send({1});
        events.update();
        events.send({2});
        events.clear();
        expect(events.empty());
        expect(events.firstId() == 2_ul);
        events.send({3});
        expect(events.byId(2).damage == 3);
        events.update();
        expect(events.size() == 1_ul);   // the new event lives its normal life
    };

    // ---- EventReader: read

    "a reader reads the events sent in the frame"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        events.send({1});
        events.send({2});
        expect(damages(reader.read(events)) == std::vector<int>{1, 2});
    };

    "a reader never reads the same event twice"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        events.send({1});
        expect(reader.read(events).size() == 1_ul);
        expect(reader.read(events).empty());
        events.send({2});
        expect(damages(reader.read(events)) == std::vector<int>{2});
        events.update();
        expect(reader.read(events).empty());   // still kept, but already read
    };

    "a reader that runs before the sender gets the event in the next frame"_test = [] {
        Events<Hit> events;
        EventReader<Hit> early;   // a system before the sender in the frame
        expect(early.read(events).empty());   // frame 1: nothing yet
        events.send({7});                       // frame 1: the sender
        events.update();                        // end of frame 1
        expect(damages(early.read(events)) == std::vector<int>{7});   // frame 2
    };

    "a reader that does not read for two frames misses the dropped events"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        events.send({1});
        events.update();
        events.update();   // {1} dropped
        events.send({2});
        expect(damages(reader.read(events)) == std::vector<int>{2});
    };

    "several readers read the same events independently"_test = [] {
        Events<Hit> events;
        EventReader<Hit> a;
        EventReader<Hit> b;
        events.send({1});
        expect(a.read(events).size() == 1_ul);
        events.send({2});
        expect(damages(b.read(events)) == std::vector<int>{1, 2});
        expect(damages(a.read(events)) == std::vector<int>{2});
    };

    "a read with no event is empty"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        const EventRange<Hit> range = reader.read(events);
        expect(range.empty());
        expect(range.size() == 0_ul);
        expect(range.begin() == range.end());
    };

    "a read does not include the events sent after it"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        events.send({1});
        const EventRange<Hit> range = reader.read(events);
        events.send({2});
        expect(damages(range) == std::vector<int>{1});
        expect(damages(reader.read(events)) == std::vector<int>{2});
    };

    "a read after clear is empty"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        events.send({1});
        events.clear();
        expect(reader.read(events).empty());
    };

    "the iterator gives access to the event's fields"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        events.send({5});
        const EventRange<Hit> range = reader.read(events);
        EventRange<Hit>::iterator it = range.begin();
        expect(it->damage == 5);
        expect((it++)->damage == 5);
        expect(it == range.end());
    };

    "a reader ahead of a new queue (ids started again) reads every event kept"_test = [] {
        Events<Hit> old;
        EventReader<Hit> reader;
        old.send({1});
        old.send({2});
        (void)reader.read(old);   // the reader is at id 2
        Events<Hit> fresh;        // a queue replaced by a new one: ids start at 0
        fresh.send({9});
        const EventRange<Hit> range = reader.read(fresh);
        expect(damages(range) == std::vector<int>{9});
        expect(reader.read(fresh).empty());
    };

    // ---- EventReader: skip

    "skip marks every event kept as read"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        events.send({1});
        events.update();
        events.send({2});
        reader.skip(events);
        expect(reader.read(events).empty());
        events.send({3});
        expect(damages(reader.read(events)) == std::vector<int>{3});
    };

    "skip on an empty queue reads the next events"_test = [] {
        Events<Hit> events;
        EventReader<Hit> reader;
        reader.skip(events);
        events.send({1});
        expect(damages(reader.read(events)) == std::vector<int>{1});
    };
}
