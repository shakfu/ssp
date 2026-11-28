#include "ScriptEngine.h"

#include <algorithm>
#include <vector>

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace ssp::engine {

const char* ScriptEngine::paramName(int i) {
    static const char* names[PARAMS] = { "p1", "p2",  "p3",  "p4",  "p5",  "p6",  "p7",  "p8",
                                         "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16" };
    return names[i];
}

bool ScriptEngine::readText(const std::string& path, std::string& text) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    text = ss.str();
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    std::string out;
    out.reserve(text.size());
    for (char c : text)
        if (c != '\r') out += c;
    text.swap(out);
    return true;
}

float ScriptEngine::ParamSpec::map(float n) const {
    return log ? min * std::pow(max / min, n) : min + (max - min) * n;
}

float ScriptEngine::ParamSpec::modulated(float n, float volts) const {
    if (volts == 0.0f) return map(n);
    if (log) {
        float v = map(n) * std::exp2(volts);
        return std::min(std::max(v, std::min(min, max)), std::max(min, max));
    }
    return map(std::min(std::max(n + 0.1f * volts, 0.0f), 1.0f));
}

float ScriptEngine::ParamSpec::unmap(float v) const {
    float n = log ? std::log(v / min) / std::log(max / min) : (v - min) / (max - min);
    return std::isfinite(n) ? std::min(std::max(n, 0.0f), 1.0f) : 0.0f;
}

// Lines starting with ; or // that hold "@pN label [min max [unit]] [log] [cv N]"
ScriptEngine::Specs ScriptEngine::parseSpecs(const std::string& text) {
    Specs specs;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        size_t c = line.find_first_not_of(" \t");
        if (c == std::string::npos || !(line[c] == ';' || line.compare(c, 2, "//") == 0)) continue;
        size_t at = line.find("@p", c);
        if (at == std::string::npos) continue;
        size_t digits = at + 2, past = digits;
        while (past < line.size() && past - digits < 2 && line[past] >= '0' && line[past] <= '9') past++;
        if (past == digits || (past < line.size() && line[past] != ' ' && line[past] != '\t')) continue;
        int i = std::atoi(line.substr(digits, past - digits).c_str()) - 1;
        if (i < 0 || i >= PARAMS) continue;
        std::istringstream words(line.substr(past));
        ParamSpec sp;
        if (!(words >> sp.label)) continue;
        std::string w;
        std::vector<std::string> rest;
        while (words >> w) rest.push_back(w);
        if (rest.size() >= 2 && rest[rest.size() - 2] == "cv") {
            int input = std::atoi(rest.back().c_str());
            if (input >= 1 && input <= CHANNELS && rest.back() == std::to_string(input)) sp.cv = input - 1;
            rest.resize(rest.size() - 2);
        }
        if (!rest.empty() && rest.back() == "log") {
            sp.log = true;
            rest.pop_back();
        }
        char* end = nullptr;
        if (rest.size() >= 2) {
            float lo = std::strtof(rest[0].c_str(), &end);
            bool okLo = *end == '\0';
            float hi = std::strtof(rest[1].c_str(), &end);
            if (okLo && *end == '\0' && lo != hi) {
                sp.min = lo;
                sp.max = hi;
                if (rest.size() >= 3) sp.unit = rest[2];
            }
        }
        if (sp.log && !(sp.min > 0.0f && sp.max > 0.0f)) sp.log = false;  // log needs a positive range
        specs[size_t(i)] = sp;
    }
    return specs;
}

void ScriptEngine::setSpecs(const Specs& specs) {
    for (int i = 0; i < PARAMS; i++) {
        min_[i].store(specs[size_t(i)].min, std::memory_order_relaxed);
        max_[i].store(specs[size_t(i)].max, std::memory_order_relaxed);
        log_[i].store(specs[size_t(i)].log, std::memory_order_relaxed);
        cv_[i].store(specs[size_t(i)].cv, std::memory_order_relaxed);
    }
    {
        std::lock_guard<std::mutex> lock(lock_);
        specs_ = specs;
    }
    specsGen_.fetch_add(1, std::memory_order_release);
}

ScriptEngine::ParamSpec ScriptEngine::spec(int i) const {
    std::lock_guard<std::mutex> lock(lock_);
    return specs_[size_t(i)];
}

float ScriptEngine::value(int i) const {
    ParamSpec sp;
    sp.min = min_[i].load(std::memory_order_relaxed);
    sp.max = max_[i].load(std::memory_order_relaxed);
    sp.log = log_[i].load(std::memory_order_relaxed);
    return sp.modulated(param(i), cvVolts(i));
}

void ScriptEngine::readCv(const float* const* in) {
    for (int i = 0; i < PARAMS; i++) {
        int c = cv_[i].load(std::memory_order_relaxed);
        cvVolts_[i].store(c >= 0 ? in[c][0] / CV_PER_VOLT : 0.0f, std::memory_order_relaxed);
    }
}

void ScriptEngine::prepare(float sampleRate, int maxBlock) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlock;
    Source src;
    {
        std::lock_guard<std::mutex> lock(lock_);
        src = hasPending_ ? pending_ : current_;
        current_ = src;
        hasPending_ = false;
    }
    running_ = false;  // the running program, if any, is at the old rate
    run(src);
}

void ScriptEngine::load(const std::string& path) {
    std::lock_guard<std::mutex> lock(lock_);
    pending_ = { path, std::string(), false };
    hasPending_ = true;
}

void ScriptEngine::loadCode(const std::string& code, const std::string& path) {
    std::lock_guard<std::mutex> lock(lock_);
    pending_ = { path, code, true };
    hasPending_ = true;
}

void ScriptEngine::idle() {
    Source src;
    bool load;
    std::deque<std::function<bool(std::string&)>> jobs;
    {
        std::lock_guard<std::mutex> lock(lock_);
        load = hasPending_;
        src = pending_;
        // path() and code() name the program while it compiles, so a preset saved meanwhile keeps it;
        // a failed choice stays named too
        if (load) current_ = src;
        hasPending_ = false;
        jobs.swap(jobs_);
    }
    if (load) run(src);
    for (auto& job : jobs) {
        std::string result;
        bool ok = job(result);
        std::lock_guard<std::mutex> lock(lock_);
        if (ok) {
            error_.clear();
            note_ = result;
            noteSeq_.fetch_add(1, std::memory_order_release);
        } else {
            error_ = result;
        }
    }
}

void ScriptEngine::post(std::function<bool(std::string&)> job) {
    std::lock_guard<std::mutex> lock(lock_);
    jobs_.push_back(std::move(job));
}

void ScriptEngine::evaluate(const std::string& part, const std::string& before, const std::string& path) {
    post([=](std::string& result) { return runPart(part, before, path, result); });
}

void ScriptEngine::removePart(int index) {
    post([=](std::string& result) { return dropPart(index, result); });
}

void ScriptEngine::clearParts() {
    post([=](std::string& result) { return dropAll(result); });
}

bool ScriptEngine::runPart(const std::string&, const std::string&, const std::string&, std::string& result) {
    result = "runs whole programs only: Ctrl-Enter";
    return false;
}

bool ScriptEngine::dropPart(int, std::string& result) {
    result = "no parts to remove";
    return false;
}

bool ScriptEngine::dropAll(std::string& result) {
    result = "no parts to clear";
    return false;
}

std::string ScriptEngine::note() const {
    std::lock_guard<std::mutex> lock(lock_);
    return note_;
}

void ScriptEngine::run(const Source& src) {
    const std::string& path = src.path;
    std::string text = src.code, err;
    auto attempt = [&](const std::string& code, const std::string& from, std::string& error) {
        compiled_.reset();
        return compile(code, from, error);
    };
    bool ok;
    if (src.hasCode) {
        ok = attempt(text, path, err);
    } else if (path.empty()) {
        ok = attempt(builtin(), path, err);
    } else if (!readProgram(path, text)) {
        ok = false;
        err = "cannot read " + path;
    } else {
        ok = attempt(text, path, err);
    }
    // nothing running: fall back to the built-in, so the plugin always sounds
    bool fellBack = false;
    if (!ok && !running_ && (src.hasCode || !path.empty())) {
        std::string ignored;
        fellBack = attempt(builtin(), std::string(), ignored);
    }
    running_ = running_ || ok || fellBack;
    auto specsOf = [&](const std::string& code) { return compiled_ ? *compiled_ : declared(code); };
    if (!fixed_ && ok) setSpecs(specsOf(path.empty() && !src.hasCode ? std::string(builtin()) : text));
    else if (!fixed_ && fellBack) setSpecs(specsOf(builtin()));
    std::lock_guard<std::mutex> lock(lock_);
    error_ = ok ? std::string() : fellBack ? err + " (built-in running)" : err;
}

std::string ScriptEngine::path() const {
    std::lock_guard<std::mutex> lock(lock_);
    return hasPending_ ? pending_.path : current_.path;
}

void ScriptEngine::rename(const std::string& path) {
    std::lock_guard<std::mutex> lock(lock_);
    if (hasPending_) pending_.path = path;
    current_.path = path;
}

bool ScriptEngine::code(std::string& code) const {
    std::lock_guard<std::mutex> lock(lock_);
    const Source& src = hasPending_ ? pending_ : current_;
    if (src.hasCode) code = src.code;
    return src.hasCode;
}

bool ScriptEngine::loading() const {
    std::lock_guard<std::mutex> lock(lock_);
    return hasPending_;
}

std::string ScriptEngine::error() const {
    std::lock_guard<std::mutex> lock(lock_);
    return error_;
}

}  // namespace ssp::engine
