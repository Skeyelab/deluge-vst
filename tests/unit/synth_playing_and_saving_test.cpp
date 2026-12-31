#include "plugins/deluge_synth/SynthProcessor.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <fstream>
#include <iterator>
#include <string>

using deluge::vst::SynthProcessor;

namespace {

std::string fixtureText(char const* name) {
	std::ifstream in(std::string(DELUGE_VST_FIXTURES_DIR) + "/" + name, std::ios::binary);
	return {std::istreambuf_iterator<char>(in), {}};
}

/// The preset as the plugin writes it once it has loaded it in peace
std::string settled(std::string const& xml) {
	SynthProcessor alone;
	REQUIRE(alone.loadDelugeXmlPreset(xml, "Settled") == Error::NONE);
	return alone.exportDelugeXmlPreset();
}

float block(SynthProcessor& plugin, juce::MidiBuffer& midi, int size = 512) {
	juce::AudioBuffer<float> audio(2, size);
	audio.clear();
	plugin.processBlock(audio, midi);
	midi.clear();
	return audio.getMagnitude(0, size);
}

float after(SynthProcessor& plugin, juce::MidiBuffer& midi, int blocks) {
	float level = 0.0f;
	for (int i = 0; i < blocks; ++i) {
		level = block(plugin, midi);
	}
	return level;
}

} // namespace

// The window's Copy and Save, or a host that saves while its audio is suspended, right after a preset was chosen
TEST_CASE("SynthGoldenAndStateTest: a preset the audio thread hasn't taken yet is exported as itself", "[ws4][state]") {
	juce::ScopedJuceInitialiser_GUI const juceIsUp;
	auto const wanted = settled(fixtureText("fm_bass.xml"));

	SynthProcessor plugin;
	REQUIRE(plugin.loadDelugeXmlPreset(fixtureText("va_subtractive_lead.xml"), "Before") == Error::NONE);
	plugin.getApvts().getParameter("lpf_freq")->setValueNotifyingHost(0.2f);
	plugin.getApvts().getParameter("mpe_enabled")->setValueNotifyingHost(1.0f);
	plugin.prepareToPlay(44100.0, 512);
	REQUIRE(plugin.loadDelugeXmlPreset(fixtureText("fm_bass.xml"), "After") == Error::NONE); // and no block follows

	SECTION("untouched") {
		CHECK(settled(plugin.exportDelugeXmlPreset()) == wanted);
	}
	SECTION("with an arpeggiator pattern drawn meanwhile") {
		auto pattern = plugin.getArpNotePattern();
		plugin.setArpNotePattern(pattern);
		CHECK(settled(plugin.exportDelugeXmlPreset()) == wanted);
	}
	SECTION("in a project") {
		juce::MemoryBlock project;
		plugin.getStateInformation(project);
		SynthProcessor reopened;
		reopened.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
		CHECK(reopened.exportDelugeXmlPreset() == wanted);
		// A preset without plugin settings turns MPE off when the audio thread takes it, so the project says so too
		CHECK(reopened.getApvts().getRawParameterValue("mpe_enabled")->load() < 0.5f);
	}
	plugin.releaseResources();
}

TEST_CASE("SynthGoldenAndStateTest: a pedal that is down stays down when the preset changes", "[ws4][midi]") {
	juce::ScopedJuceInitialiser_GUI const juceIsUp;
	SynthProcessor plugin;
	plugin.prepareToPlay(44100.0, 512);
	juce::MidiBuffer midi;
	midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
	(void)block(plugin, midi);
	plugin.resetToInitPatch(); // a saw that sounds as long as it is held
	midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(100)), 0);
	(void)block(plugin, midi);
	midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
	CHECK(after(plugin, midi, 172) > 0.001f);
	midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);
	CHECK(after(plugin, midi, 344) < 0.001f);
	plugin.releaseResources();
}

TEST_CASE("SynthGoldenAndStateTest: a note ends however much MIDI comes before its note-off", "[ws4][midi]") {
	juce::ScopedJuceInitialiser_GUI const juceIsUp;
	double const sampleRate = GENERATE(44100.0, 48000.0);
	int const size = GENERATE(512, 2048); // the second is larger than what the host announced
	bool const pedal = GENERATE(false, true);
	SynthProcessor plugin;
	plugin.prepareToPlay(sampleRate, 512);
	juce::MidiBuffer midi;
	midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(100)), 0);
	if (pedal) {
		midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 1);
		midi.addEvent(juce::MidiMessage::noteOff(1, 60), 2);
	}
	CHECK(after(plugin, midi, 20) > 0.001f);
	for (int i = 0; i < 2000; ++i) {
		midi.addEvent(juce::MidiMessage::controllerEvent(1, 74, i % 128), i / 5);
	}
	midi.addEvent(pedal ? juce::MidiMessage::controllerEvent(1, 64, 0) : juce::MidiMessage::noteOff(1, 60), 450);
	(void)block(plugin, midi, size);
	CHECK(after(plugin, midi, 400) < 0.001f);
	plugin.releaseResources();
}
