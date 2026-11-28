#pragma once


#include <cmath>
#include <limits>

#include <juce_audio_processors/juce_audio_processors.h>

#include "SSP.h"

namespace ssp {

// p's value in its own range
inline float value(const juce::RangedAudioParameter& p) {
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

protected:
    void valueChanged(float newValue) override {
        if (valueCallback_) valueCallback_(paramID, newValue);
    }

private:
    //    unsigned PID_;
    ParamCallback valueCallback_;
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

}  // namespace ssp