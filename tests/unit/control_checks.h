#pragma once

#include "common/ui/deluge_knob.h"
#include "common/ui/rgb_pad_button.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace deluge::vst::tests {

/// Children, and the pages of tabs that aren't in front, which have no parent
inline juce::Array<juce::Component*> childrenOf(juce::Component& root) {
	auto children = root.getChildren();
	if (auto* tabs = dynamic_cast<juce::TabbedComponent*>(&root)) {
		for (int i = 0; i < tabs->getNumTabs(); ++i) {
			children.addIfNotAlreadyThere(tabs->getTabContentComponent(i));
		}
	}
	return children;
}

/// Calls visit(control, title, tooltip) for each slider, box and pad, also on pages that aren't shown.
template <typename Visit>
void forEachControl(juce::Component& root, Visit&& visit) {
	for (auto* child : childrenOf(root)) {
		if (auto* tip = dynamic_cast<juce::SettableTooltipClient*>(child);
		    tip != nullptr
		    && (dynamic_cast<juce::Slider*>(child) != nullptr || dynamic_cast<juce::ComboBox*>(child) != nullptr
		        || dynamic_cast<ui::RgbPadButton*>(child) != nullptr)) {
			visit(*child, child->getTitle(), tip->getTooltip());
		}
		forEachControl(*child, visit);
	}
}

/// A knob in the window reads as the same parameter does in the host.
inline void checkKnobsReadAsInTheHost(juce::Component& root, juce::AudioProcessorValueTreeState& apvts) {
	if (auto* knob = dynamic_cast<ui::DelugeKnob*>(&root)) {
		if (auto* param = apvts.getParameter(knob->getBoundParamId())) {
			for (float const norm : {0.0f, 0.123456f, 0.4999f, 0.5f, 0.77f, 1.0f}) {
				INFO(knob->getBoundParamId() << " at " << norm);
				float const shown = param->convertFrom0to1(param->convertTo0to1(param->convertFrom0to1(norm)));
				CHECK(knob->slider().getTextFromValue(shown) == param->getText(param->convertTo0to1(shown), 0));
			}
		}
	}
	for (auto* child : childrenOf(root)) {
		checkKnobsReadAsInTheHost(*child, apvts);
	}
}

/// What the host shows can be typed back in, and looking at it changes nothing.
inline void checkTextsSurviveTyping(juce::AudioProcessor& plugin) {
	for (auto* p : plugin.getParameters()) {
		auto* param = dynamic_cast<juce::RangedAudioParameter*>(p);
		if (dynamic_cast<juce::AudioParameterFloat*>(p) == nullptr) {
			continue;
		}
		float const before = param->getValue();
		for (int i = 0; i <= 1000; ++i) {
			float const norm = static_cast<float>(i) / 1000.0f;
			auto const text = param->getText(norm, 0);
			float const typed = param->getValueForText(text);
			if (std::abs(typed - norm) > 0.0051f || param->getText(typed, 0) != text || text.startsWith("-0.0 ")
			    || text == "-0.00") {
				FAIL_CHECK(param->paramID << " at " << norm << " shows " << text << ", which reads as " << typed);
				break;
			}
		}
		CHECK(param->getValue() == before);
	}
}

} // namespace deluge::vst::tests
