#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace deluge::vst::ui {

/// A page that scrolls with the wheel, and remembers when it last did.
class ScrollPage final : public juce::Viewport {
public:
	/// True while one scroll goes on, also after it has reached the end of the page.
	[[nodiscard]] bool isScrollingAt(juce::Time now) const noexcept {
		return (now - lastScroll_).inMilliseconds() < kScrollGapMs;
	}

	void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
		if (e.eventComponent == this && useMouseWheelMoveIfNeeded(e, wheel)) {
			lastScroll_ = e.eventTime;
			return;
		}
		if (isScrollingAt(e.eventTime)) {
			lastScroll_ = e.eventTime;
		}
		juce::Component::mouseWheelMove(e, wheel);
	}

private:
	static constexpr int kScrollGapMs = 300;
	juce::Time lastScroll_;
};

/// Turns with the wheel, unless the page is being scrolled and only brought this slider under the pointer.
class WheelSlider final : public juce::Slider {
public:
	using juce::Slider::Slider;

	void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
		const auto* page = findParentComponentOfClass<ScrollPage>();
		if (page != nullptr && page->isScrollingAt(e.eventTime)) {
			juce::Component::mouseWheelMove(e, wheel); // on to the page
			return;
		}
		juce::Slider::mouseWheelMove(e, wheel);
	}
};

} // namespace deluge::vst::ui
