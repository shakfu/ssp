#pragma once


#include <atomic>
#include <cmath>
#include <limits>

#include <juce_audio_processors/juce_audio_processors.h>

#include "SSP.h"

namespace ssp {

// A parameter whose value the plugin moves without changing the parameter, as CV does. Controls
// draw the moved value beside the parameter's own.
class ModulatedParameter {
public:
    virtual ~ModulatedParameter() = default;
    // Message thread: the moved value, normalised 0..1; negative when nothing moves it.
    virtual float modulatedValue() const = 0;
};

class BaseFloatParameter : public juce::AudioParameterFloat {
public:
    typedef std::function<void(const juce::String& id, float v)> ParamCallback;

    BaseFloatParameter(juce::String parameterID, juce::String parameterName, float minValue, float maxValue,
                       float defaultValue, ParamCallback callback = nullptr)
        : juce::AudioParameterFloat(parameterID, parameterName, minValue, maxValue, defaultValue),
          valueCallback_(callback) {}

    BaseFloatParameter(juce::String parameterID, juce::String parameterName, float minValue, float maxValue,
                       float defaultValue, float inc, ParamCallback callback = nullptr)
        : juce::AudioParameterFloat(parameterID, parameterName, juce::NormalisableRange<float>(minValue, maxValue, inc),
                                    defaultValue),
          valueCallback_(callback) {}

    // Audio thread, each block: the CV a mapping in the general panel applies, normalised, added to the value
    // or in its place. clearCv() returns the parameter to its value alone.
    void setCv(float v, bool replace) {
        cvReplace_.store(replace, std::memory_order_relaxed);
        if (std::isnan(cv_.exchange(v, std::memory_order_relaxed))) cvActive_.fetch_add(1, std::memory_order_relaxed);
    }
    void clearCv() {
        if (!std::isnan(cv_.exchange(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed)))
            cvActive_.fetch_sub(1, std::memory_order_relaxed);
    }
    ~BaseFloatParameter() override { clearCv(); }
    // any parameter of this plugin with CV, so that ssp::value() can skip the lookup while none has
    static bool anyCv() { return cvActive_.load(std::memory_order_relaxed) > 0; }
    bool hasCv() const { return !std::isnan(cv_.load(std::memory_order_relaxed)); }
    // Any thread: the value as the plugin plays it, normalised: getValue() with the mapping's CV, if any
    float effective() const {
        float value = convertTo0to1(get());  // AudioParameterFloat's getValue(), which it keeps private
        float cv = cv_.load(std::memory_order_relaxed);
        if (std::isnan(cv)) return value;
        float v = cvReplace_.load(std::memory_order_relaxed) ? cv : value + cv;
        return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    }

protected:
    void valueChanged(float newValue) override {
        if (valueCallback_) valueCallback_(paramID, newValue);
    }

private:
    //    unsigned PID_;
    ParamCallback valueCallback_;
    std::atomic<float> cv_{ std::numeric_limits<float>::quiet_NaN() };
    std::atomic<bool> cvReplace_{ false };
    static inline std::atomic<int> cvActive_{ 0 };  // per plugin binary: each links its own copy
};

// A float parameter whose moved value, in its own range, comes from the plugin once it calls movedBy();
// until then, and while the function returns NaN, nothing moves it.
class ModulatedFloatParameter : public BaseFloatParameter, public ModulatedParameter {
public:
    using BaseFloatParameter::BaseFloatParameter;
    // `moved` runs on the message thread; it reads what the audio thread last stored
    void movedBy(std::function<float()> moved) { moved_ = std::move(moved); }
    float modulatedValue() const override {
        float m = moved_ ? moved_() : std::numeric_limits<float>::quiet_NaN();
        return std::isnan(m) ? -1.0f : convertTo0to1(m);
    }

private:
    std::function<float()> moved_;
};


class BaseBoolParameter : public juce::AudioParameterBool {
public:
    typedef std::function<void(const juce::String& id, bool b)> ParamCallback;

    BaseBoolParameter(juce::String parameterID, juce::String parameterName, bool defaultValue,
                      ParamCallback callback = nullptr)
        : juce::AudioParameterBool(parameterID, parameterName, defaultValue), valueCallback_(callback) {}


protected:
    void valueChanged(bool newValue) override {
        if (valueCallback_) valueCallback_(paramID, newValue);
    }

private:
    ParamCallback valueCallback_;
};


class BaseChoiceParameter : public juce::AudioParameterChoice {
public:
    typedef std::function<void(const juce::String& id, int v)> ParamCallback;

    BaseChoiceParameter(const juce::String& parameterID, const juce::String& parameterName,
                        const juce::StringArray& choices, int defaultItemIndex, ParamCallback callback = nullptr)
        : juce::AudioParameterChoice(parameterID, parameterName, choices, defaultItemIndex), valueCallback_(callback) {}

protected:
    void valueChanged(int newValue) override {
        if (valueCallback_) valueCallback_(paramID, newValue);
    }

private:
    ParamCallback valueCallback_;
};

// p's value in its own range, as the plugin plays it: with a CV mapping's CV, for a float parameter
inline float value(const juce::RangedAudioParameter& p) {
    if (BaseFloatParameter::anyCv())
        if (auto* f = dynamic_cast<const BaseFloatParameter*>(&p)) return f->convertFrom0to1(f->effective());
    return p.convertFrom0to1(p.getValue());
}
// rounded, for choice and integer parameters
inline int whole(const juce::RangedAudioParameter& p) {
    return int(std::lround(value(p)));
}
// Sets p to v, in its own range, as one gesture, as a control does: the host records it as an edit.
inline void setParam(juce::RangedAudioParameter& p, float v) {
    p.beginChangeGesture();
    p.setValueNotifyingHost(p.convertTo0to1(v));
    p.endChangeGesture();
}

}  // namespace ssp