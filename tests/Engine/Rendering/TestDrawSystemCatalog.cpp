#include <boost/ut.hpp>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "Engine/Rendering/DrawSystemCatalog.hpp"
#include "Support/CaptureCerr.hpp"
#include "Support/TestDrawSystems.hpp"

using namespace boost::ut;
using namespace metrov;

// Draw systems of these tests only, with names nobody else uses: the catalog
// is process-wide.
namespace catalogtest {
    class Plain : public IDrawSystem {
        public:
            void draw(ECS::Registry&, RenderService&) override {}
            std::string name() const override { return "catalogtest::Plain"; }
    };

    class Typed : public IDrawSystem {
        public:
            void draw(ECS::Registry&, RenderService&) override {}
            std::string name() const override { return "catalogtest::Typed"; }
    };

    // Registered under another name than its name().
    class Misnamed : public IDrawSystem {
        public:
            void draw(ECS::Registry&, RenderService&) override {}
            std::string name() const override { return "catalogtest::SomethingElse"; }
    };

    bool contains(const std::vector<std::string>& names, const std::string& name) {
        return std::find(names.begin(), names.end(), name) != names.end();
    }
}

void run_draw_system_catalog_tests() {
    DrawSystemCatalog& catalog = DrawSystemCatalog::instance();

    "instance is one catalog for the whole process"_test = [&catalog] {
        expect(&DrawSystemCatalog::instance() == &catalog);
    };

    // ---- add (factory)

    "add registers a factory under a name"_test = [&catalog] {
        const std::size_t before = catalog.size();
        expect(catalog.add("catalogtest::Plain", [] { return std::make_unique<catalogtest::Plain>(); }));
        expect(catalog.has("catalogtest::Plain"));
        expect(catalog.size() == before + 1);
    };

    "add refuses a name already taken"_test = [&catalog] {
        const std::size_t before = catalog.size();
        expect(!catalog.add("catalogtest::Plain", [] { return std::make_unique<catalogtest::Plain>(); }));
        expect(catalog.size() == before);
    };

    "add refuses an empty name"_test = [&catalog] {
        const std::size_t before = catalog.size();
        expect(!catalog.add("", [] { return std::make_unique<catalogtest::Plain>(); }));
        expect(!catalog.has(""));
        expect(catalog.size() == before);
    };

    "add refuses an empty draw system factory"_test = [&catalog] {
        expect(!catalog.add("catalogtest::NoFactory", DrawSystemCatalog::Factory{}));
        expect(!catalog.has("catalogtest::NoFactory"));
    };

    // ---- add<T>

    "add<T> registers a type built with its default constructor"_test = [&catalog] {
        expect(catalog.add<catalogtest::Typed>("catalogtest::Typed"));
        const std::unique_ptr<IDrawSystem> system = catalog.create("catalogtest::Typed");
        expect((system != nullptr) >> fatal);
        expect(system->name() == "catalogtest::Typed");
    };

    "add<T> refuses a name already taken and an empty name"_test = [&catalog] {
        expect(!catalog.add<catalogtest::Typed>("catalogtest::Typed"));
        expect(!catalog.add<catalogtest::Typed>(""));
    };

    // ---- has

    "has is false for an unknown name"_test = [&catalog] {
        expect(!catalog.has("catalogtest::Unknown"));
        expect(!catalog.has(""));
    };

    // ---- create

    "create builds a new draw system each time"_test = [&catalog] {
        const std::unique_ptr<IDrawSystem> a = catalog.create("catalogtest::Plain");
        const std::unique_ptr<IDrawSystem> b = catalog.create("catalogtest::Plain");
        expect((a != nullptr && b != nullptr) >> fatal);
        expect(a.get() != b.get());
    };

    "create of an unknown name gives nothing"_test = [&catalog] {
        expect(catalog.create("catalogtest::Unknown") == nullptr);
    };

    "create gives nothing when the factory returns nothing"_test = [&catalog] {
        expect(catalog.add("catalogtest::Null", [] { return std::unique_ptr<IDrawSystem>{}; }));
        expect(catalog.create("catalogtest::Null") == nullptr);
    };

    "create refuses a draw system whose name() differs, and records it"_test = [&catalog] {
        expect(catalog.add<catalogtest::Misnamed>("catalogtest::Misnamed"));
        const std::size_t errorsBefore = catalog.errors().size();
        CaptureCerr cerr;

        expect(catalog.create("catalogtest::Misnamed") == nullptr);

        expect(catalog.errors().size() == errorsBefore + 1);
        expect(catalog.errors().back() == "catalogtest::Misnamed: name() returns 'catalogtest::SomethingElse'");
        expect(cerr.count("[draw systems] catalogtest::Misnamed") == 1_u);
    };

    "create lets the exceptions of the factory through"_test = [&catalog] {
        expect(catalog.add("catalogtest::Throws", []() -> std::unique_ptr<IDrawSystem> {
            throw std::runtime_error("constructor failed");
        }));
        expect(throws<std::runtime_error>([&catalog] { (void)catalog.create("catalogtest::Throws"); }));
    };

    // ---- names, size

    "names lists every registered name, sorted"_test = [&catalog] {
        const std::vector<std::string> names = catalog.names();
        expect(names.size() == catalog.size());
        expect(std::is_sorted(names.begin(), names.end()));
        expect(catalogtest::contains(names, "catalogtest::Plain"));
        expect(catalogtest::contains(names, "drawtest::First"));
        expect(!catalogtest::contains(names, "catalogtest::Unknown"));
    };

    // ---- errors, recordError

    "recordError appends to errors and prints on std::cerr"_test = [&catalog] {
        const std::size_t before = catalog.errors().size();
        CaptureCerr cerr;
        catalog.recordError("catalogtest::Manual", "went wrong");
        expect(catalog.errors().size() == before + 1);
        expect(catalog.errors().back() == "catalogtest::Manual: went wrong");
        expect(cerr.text() == "[draw systems] catalogtest::Manual: went wrong\n");
    };

    // ---- E_DRAW_SYSTEM

    "E_DRAW_SYSTEM registers the draw system under its name before main"_test = [&catalog] {
        expect(catalog.has("drawtest::First"));
        expect(catalog.has("drawtest::Second"));
        const std::unique_ptr<IDrawSystem> system = catalog.create("drawtest::First");
        expect((system != nullptr) >> fatal);
        expect(system->name() == "drawtest::First");
    };

    "the registration refuses an empty name, with an error"_test = [&catalog] {
        const std::size_t before = catalog.errors().size();
        CaptureCerr cerr;
        expect(!draw_detail::registerDrawSystem<catalogtest::Plain>(""));
        expect(catalog.errors().size() == before + 1);
        expect(catalog.errors().back() == ": a draw system needs a non-empty name");
    };

    "the registration refuses a name already taken, with an error"_test = [&catalog] {
        const std::size_t before = catalog.errors().size();
        CaptureCerr cerr;
        expect(!draw_detail::registerDrawSystem<drawtest::First>("drawtest::First"));
        expect(catalog.errors().size() == before + 1);
        expect(catalog.errors().back() == "drawtest::First: the name is already taken by another draw system");
    };

    "the registration of a new name succeeds"_test = [&catalog] {
        expect(draw_detail::registerDrawSystem<catalogtest::Plain>("catalogtest::Registered"));
        expect(catalog.has("catalogtest::Registered"));
    };
}
