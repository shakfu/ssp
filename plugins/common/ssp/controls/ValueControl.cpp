#include "ValueControl.h"

namespace ssp {

inline float constrain(float v, float vMin, float vMax) {
    return std::max<float>(vMin, std::min<float>(vMax, v));
}

inline juce::String toString(float v) {
    if (v > -0.0001f && v < 0.0001f) { return juce::String(0.0f, 2, false); }
    return juce::String(v, 2, false);
}


BaseValueControl::BaseValueControl(const std::string& name, const std::string& label, float min, float max, float def)
    : name_(name), label_(label), value_(def), min_(min), max_(max), active_(false) {
}

void BaseValueControl::set(float v) {
    float nv = constrain(v, min_, max_);
    if (nv != value_) {
        value_ = nv;
        valueChanged(nv);
    }
}


void BaseValueControl::valueChanged(float) {
    repaint();
}


ListValueControl::ListValueControl(const std::string& name, std::function<void(float idx, const std::string& str)> cb,
                                   std::vector<std::string> values, float def, int fh)
    : BaseValueControl(name, "", values.empty() ? 0 : 1, values.size(), values.empty() ? 0 : def),
      callback_(cb),
      values_(values),
      fh_(fh) {
}

void ListValueControl::inc(bool coarse) {
    set(value_ + 1);
}

void ListValueControl::dec(bool coarse) {
    set(value_ - 1);
}

void ListValueControl::reset() {
    set(default_);
}

void ListValueControl::setValues(std::vector<std::string>& v, int selIdx) {
    values_ = v;
    min_ = 0;
    max_ = v.size() - 1;
    default_ = min_;
    if (selIdx > -1)
        set(selIdx);
    else
        set(default_);
}

void ListValueControl::valueChanged(float nv) {
    BaseValueControl::valueChanged(nv);
    std::string val;
    if (!values_.empty()) val = values_[(unsigned)nv];
    if (callback_) callback_(nv, val);
}

void ListValueControl::paint(juce::Graphics& g) {
    int h = getHeight();
    int w = getWidth();

    g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), fh_, juce::Font::plain)));

    g.setColour(fg_);
    g.drawText(name_, 0, 0, w, fh_, juce::Justification::centred);

    juce::String val;
    if (!values_.empty()) val = values_[(unsigned)value_];
    if (!label_.empty()) { val = val + " " + label_; }
    g.setColour(juce::Colours::white);
    g.drawText(val, 0, h / 2, w, fh_, juce::Justification::centred);
}

}  // namespace ssp
