// ssp::engine::ScriptEngine with stand-in engines: where a program's controls come from. Built and
// run by test_script_engine.py.

#include <string>

#include "engine/ScriptEngine.h"

#include "Check.h"

using ssp::engine::ScriptEngine;

// compiles anything but "bad"; the specs come from @pN lines, as csnd's and chuk's do
struct Parsed : ScriptEngine {
    const char* builtin() const override { return "; @p1 level 0 1"; }
    void process(const float* const*, float* const*, int) override {}
    bool compile(const std::string& text, const std::string&, std::string& error) override {
        if (text == "bad") error = "bad";
        return text != "bad";
    }
};

// fixed controls, as alda and sapf declare them
struct Fixed : Parsed {
    Fixed() {
        Specs s;
        s[0].label = "tempo";
        declare(s);
    }
};

// the compiler gives the controls, as fstr and scsy read them
struct Compiled : Parsed {
    bool compile(const std::string& text, const std::string& path, std::string& error) override {
        if (!Parsed::compile(text, path, error)) return false;
        Specs s;
        s[1].label = "from compiler";
        compiled(s);
        return true;
    }
};

template <typename E>
static void load(E& e, const std::string& code) {
    e.loadCode(code, "");
    e.idle();
}

int main() {
    Parsed p;
    p.prepare(48000.0f, 64);
    load(p, "; @p2 cutoff 20 20000 Hz log\n");
    CHECK(p.spec(1).label == "cutoff" && p.spec(1).log && p.spec(0).label.empty());
    load(p, "bad");  // a failed compile keeps the running program's controls
    CHECK(p.spec(1).label == "cutoff" && !p.error().empty());

    Fixed f;
    f.prepare(48000.0f, 64);
    load(f, "; @p2 cutoff 20 20000\n");  // @pN lines do not replace declared controls
    CHECK(f.spec(0).label == "tempo" && f.spec(1).label.empty());

    Compiled c;
    c.prepare(48000.0f, 64);
    load(c, "; @p1 ignored 0 1\n");  // the compiler's, not the @pN lines
    CHECK(c.spec(1).label == "from compiler" && c.spec(0).label.empty());

    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
