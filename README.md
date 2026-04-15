# Morph Match – JUCE Prototype

This zip contains a **minimal JUCE VST3 prototype** for the visual-first reference matching concept we discussed.

## Included now
- Futuristic dark UI with a cyberpunk-inspired color palette
- Large center **Morph Field** visual
- Always-visible panel toggle button
- Minimal **Morph** slider
- Reference waveform area with draggable section handles
- Basic placeholder DSP: the Morph slider currently applies a gentle stereo-width enhancement so the control does something audible right away

## Not finished yet
This is **not** a full reference-matching engine yet. The following parts are still placeholders / next steps:
- importing and decoding a real reference audio file
- averaging the selected reference region
- actual tonal-balance matching
- actual stereo-field matching by frequency bands
- chorus/loudest-section auto-detection from audio
- advanced safety logic and AI-assisted matching

## File layout
- `CMakeLists.txt`
- `Source/PluginProcessor.h`
- `Source/PluginProcessor.cpp`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`

## Build notes
This project expects a JUCE checkout at:

`./JUCE`

If your JUCE folder is elsewhere, update the `add_subdirectory(JUCE)` line in `CMakeLists.txt`.

## Suggested next build steps
1. Add a file-loader panel for the reference audio.
2. Decode audio into a buffer with `juce::AudioFormatManager`.
3. Use the selection handles to define the analysis range.
4. Compute averaged spectrum for the selected reference segment.
5. Compare the current input spectrum vs. reference.
6. Drive EQ / width matching from the Morph slider.

## Notes
I kept this version focused on **visual direction + interaction structure** so you can open it, style it further, and extend it inside your existing JUCE workflow.
