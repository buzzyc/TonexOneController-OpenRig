/*
 Copyright (C) 2026  buzzyc (fork of TonexOneController by Greg Smith)
 Catalog labels: Copyright (c) 2026 askit.fun (MIT)

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at http://www.apache.org/licenses/LICENSE-2.0
Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.

OpenRig catalog data reproduced from public tonex-one/nam-a2/docs/
sysex-catalog.json at 969ccf5459e603108dfb79a1f564633ab5819fe7
(unchanged in v1.5.20-rc.1). The OpenRig data remains under the MIT
License, Copyright (c) 2026 askit.fun.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "openrig_catalog.h"

static const OpenRigCatalogModel k_models[] = {
    { 1, 0, "Classic Gate", { "Threshold", "Release", "Hold", "Floor" }, 0x0F },
    { 1, 1, "Hard Metal Gate", { "Threshold", "Release", "Hold", "Unused" }, 0x07 },
    { 1, 2, "Downward Expander (Sentry/Zuul)", { "Threshold", "Ratio", "Knee", "Release" }, 0x0F },
    { 2, 0, "Opto", { "Compression", "Speed", "Blend", "Level" }, 0x0F },
    { 2, 1, "VCA Studio", { "Threshold", "Ratio", "Attack", "Level" }, 0x0F },
    { 2, 2, "Dyna", { "Sensitivity", "Attack", "Tone", "Output" }, 0x0F },
    { 2, 3, "Ross", { "Sustain", "Attack", "Tone", "Level" }, 0x0F },
    { 2, 4, "Blend", { "Sustain", "Blend", "Tone", "Level" }, 0x0F },
    { 2, 5, "CS-3", { "Sustain", "Attack", "Tone", "Level" }, 0x0F },
    { 2, 6, "FET", { "Input", "Ratio", "Release", "Output" }, 0x0F },
    { 2, 7, "Squeezer", { "Squeeze", "Tone", "Blend", "Level" }, 0x0F },
    { 3, 0, "TS808 Overdrive", { "Drive", "Tone", "Level", "Clean Blend" }, 0x0F },
    { 3, 1, "Klon Centaur", { "Drive", "Tone", "Level", "Clean Blend" }, 0x0F },
    { 3, 2, "ProCo RAT", { "Drive", "Tone", "Level", "Clean Blend" }, 0x0F },
    { 3, 3, "Big Muff Fuzz", { "Drive", "Tone", "Level", "Clean Blend" }, 0x0F },
    { 3, 4, "Bluesbreaker", { "Drive", "Tone", "Level", "Clean Blend" }, 0x0F },
    { 3, 5, "Treble Booster", { "Drive", "Tone", "Level", "Clean Blend" }, 0x0F },
    { 3, 6, "Boss SD-1 Super OD", { "Drive", "Tone", "Level", "Clean Blend" }, 0x0F },
    { 4, 0, "3-Band Amp Stack", { "Bass", "Mid", "Treble", "Presence" }, 0x0F },
    { 4, 1, "Modern Mid-Scoop", { "Bass", "Mid", "Treble", "Presence" }, 0x0F },
    { 4, 2, "Warm British", { "Bass", "Mid", "Treble", "Presence" }, 0x0F },
    { 4, 3, "Studio Tilt", { "Bass", "Mid", "Treble", "Presence" }, 0x0F },
    { 4, 4, "3-Band Parametric", { "Unused", "Unused", "Unused", "Unused" }, 0x00 },
    { 4, 5, "10-Band Graphic", { "Unused", "Unused", "Unused", "Unused" }, 0x00 },
    { 4, 6, "5 / 10-Band Parametric", { "Unused", "Unused", "Unused", "Unused" }, 0x00 },
    { 4, 7, "5-Band Mesa Mark GEQ", { "Unused", "Unused", "Unused", "Unused" }, 0x00 },
    { 5, 0, "Auto-Wah (Env Up)", { "Sensitivity", "Resonance", "Range", "Mix" }, 0x0F },
    { 5, 1, "Funk Wah (Env Down)", { "Sensitivity", "Resonance", "Range", "Mix" }, 0x0F },
    { 5, 2, "CryBaby Manual Wah", { "Pedal", "Resonance", "Range", "Mix" }, 0x0F },
    { 5, 3, "Q-Tron Bandpass", { "Sensitivity", "Resonance", "Range", "Mix" }, 0x0F },
    { 5, 4, "LFO Auto-Filter", { "Rate", "Resonance", "Range", "Mix" }, 0x0F },
    { 6, 0, "Stereo Chorus", { "Rate", "Depth", "Mix", "Feedback" }, 0x0F },
    { 6, 1, "Tri-Chorus", { "Rate", "Depth", "Mix", "Unused" }, 0x07 },
    { 6, 2, "Classic Flanger", { "Rate", "Depth", "Mix", "Feedback" }, 0x0F },
    { 6, 3, "Jet Thru-Zero Flanger", { "Rate", "Depth", "Mix", "Feedback" }, 0x0F },
    { 6, 4, "Pitch Vibrato", { "Rate", "Depth", "Mix", "Unused" }, 0x07 },
    { 7, 0, "4-Stage Phaser", { "Rate", "Depth", "Mix", "Feedback" }, 0x0F },
    { 7, 1, "8-Stage Phaser", { "Rate", "Depth", "Mix", "Feedback" }, 0x0F },
    { 7, 2, "Uni-Vibe", { "Rate", "Depth", "Mix", "Feedback" }, 0x0F },
    { 7, 3, "Optical Tremolo", { "Rate", "Depth", "Mix", "Stereo Spread" }, 0x0F },
    { 7, 4, "Harmonic Tremolo", { "Rate", "Depth", "Mix", "Stereo Spread" }, 0x0F },
    { 7, 5, "Rotary Speaker", { "Horn Speed", "Depth", "Mix", "Unused" }, 0x07 },
    { 8, 0, "Octave Down (-1)", { "Octave", "Dry", "Tone", "Window" }, 0x0F },
    { 8, 1, "Octave Up (+1)", { "Octave", "Dry", "Tone", "Window" }, 0x0F },
    { 8, 2, "Organ (-1 & +1)", { "Sub (-1)", "Up (+1)", "Dry", "Tone" }, 0x0F },
    { 8, 3, "Detune Doubler", { "Detune", "Mix", "Window", "Tone" }, 0x0F },
    { 8, 4, "Whammy Pitch", { "Pitch", "Mix", "Tone", "Window" }, 0x0F },
    { 8, 5, "Drop Tune (0..-12 st)", { "Drop", "Tracking", "Tone", "Mix" }, 0x0F },
    { 8, 6, "Intelligent Harmonizer", { "Key", "Scale", "Interval", "Mix" }, 0x0F },
    { 8, 7, "Pitch Glide", { "Interval", "Rise", "Fall", "Mix" }, 0x0F },
    { 9, 0, "Tape Stereo", { "Time", "Feedback", "Mix", "Tone" }, 0x0F },
    { 9, 1, "Ping-Pong", { "Time", "Feedback", "Mix", "Tone" }, 0x0F },
    { 9, 2, "Crisp Digital", { "Time", "Feedback", "Mix", "Tone" }, 0x0F },
    { 9, 3, "Analog BBD", { "Time", "Feedback", "Mix", "Tone" }, 0x0F },
    { 9, 4, "Modulated Delay", { "Time", "Feedback", "Mix", "Mod Depth" }, 0x0F },
    { 9, 5, "Slapback", { "Time", "Feedback", "Mix", "Tone" }, 0x0F },
    { 9, 6, "4-Tap Modulated", { "Time", "Feedback", "Mix", "Mod Depth" }, 0x0F },
    { 9, 7, "Reverse", { "Time", "Feedback", "Mix", "Tone" }, 0x0F },
    { 10, 0, "Hall", { "Decay", "Damping", "Mix", "Stereo Width" }, 0x0F },
    { 10, 1, "Plate", { "Decay", "Damping", "Mix", "Stereo Width" }, 0x0F },
    { 10, 2, "Spring", { "Decay", "Damping", "Mix", "Stereo Width" }, 0x0F },
    { 10, 3, "Studio Room", { "Decay", "Damping", "Mix", "Stereo Width" }, 0x0F },
    { 10, 4, "Ambient Shimmer (+1 Oct)", { "Decay", "Damping", "Mix", "Shimmer Amount" }, 0x0F },
    { 10, 5, "Studio Plate", { "Decay", "Damping", "Mix", "Stereo Width" }, 0x0F },
    { 10, 6, "Cloud", { "Decay", "Damping", "Mix", "Stereo Width" }, 0x0F },
    { 10, 7, "Shimmer Plate", { "Decay", "Damping", "Mix", "Shimmer" }, 0x0F },
    { 11, 0, "Dreadnought", { "Body", "Tone", "Piezo", "Level" }, 0x0F },
    { 11, 1, "Jumbo", { "Body", "Tone", "Piezo", "Level" }, 0x0F },
    { 11, 2, "Parlor", { "Body", "Tone", "Piezo", "Level" }, 0x0F },
    { 11, 3, "Nylon", { "Body", "Tone", "Piezo", "Level" }, 0x0F },
    { 11, 4, "12-String Dread", { "Body", "Tone", "12-String", "Level" }, 0x0F },
    { 11, 5, "12-String Jumbo", { "Body", "Tone", "12-String", "Level" }, 0x0F },
    { 12, 0, "Latch (Tap to Hold)", { "Pad Level", "Rise", "Fall", "Tone" }, 0x0F },
    { 12, 1, "Momentary (Hold to Sustain)", { "Pad Level", "Rise", "Fall", "Tone" }, 0x0F },
    { 13, 0, "RC Booster", { "Gain", "Treble", "Volume", "Bass" }, 0x0F },
    { 13, 1, "Fuzz Face (Germanium)", { "Fuzz", "Bias", "Volume", "Input" }, 0x0F },
    { 13, 2, "Fuzz Face (Silicon)", { "Fuzz", "Bias", "Volume", "Input" }, 0x0F },
    { 14, 0, "Fundamental", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 14, 1, "Octave", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 14, 2, "Octave + 5th", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 14, 3, "Two Octaves", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 14, 4, "Fundamental (Hold)", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 14, 5, "Octave (Hold)", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 14, 6, "Octave + 5th (Hold)", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 14, 7, "Two Octaves (Hold)", { "Level", "Onset", "Sensitivity", "Drift" }, 0x0F },
    { 15, 0, "Dynamic EQ", { "Amount", "Level", "Threshold", "Unused" }, 0x07 },
    { 32, 0, "NAM A2-Lite Capture (.nam / .namb)", { "Input", "Output", "Mix", "Align Delay" }, 0x0F },
    { 32, 1, "Fender '65 Twin Reverb (Blackface Clean)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 2, "Fender '59 Bassman Tweed (Warm Blues Breakup)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 3, "Roland JC-120 Jazz Chorus (Pristine Solid-State)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 4, "Dumble Overdrive Special (Smooth Fusion Lead)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 5, "Vox AC30 Top Boost (British Class-A EL84 Chime)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 6, "Marshall 1959 Super Lead Plexi (Classic Rock)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 7, "Marshall JCM800 2203 (80s Hard Rock Crunch)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 8, "Orange Rockerverb 100 (Thick British Crunch)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 9, "Mesa Boogie Dual Rectifier (Modern High-Gain)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 10, "Mesa Boogie Mark IIC+ / Mark V (Tight Liquid Lead)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 11, "Peavey 5150 / EVH 5150 III (Blistering Metal)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 12, "Soldano SLO-100 (Singing High-Gain Harmonics)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 13, "Friedman BE-100 (Hot-Rodded British Plexi)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 14, "Diezel VH4 Ch 3 (Percussive Prog Metal)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 15, "Ampeg SVT Classic (300W Tube Bass Amp)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 32, 16, "Darkglass B7K Ultra (Modern Metal Bass Drive)", { "Preamp Gain", "Master", "Presence", "Level" }, 0x0F },
    { 33, 0, "Custom Uploaded .wav Impulse Response", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 1, "Mesa Boogie Rectifier 4x12 (Celestion Vintage 30)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 2, "Marshall 1960A 4x12 (Celestion Greenback G12M-25)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 3, "Marshall 1960B 4x12 (Celestion G12T-75)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 4, "EVH 5150 III 4x12 (Celestion G12EVH)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 5, "Orange PPC412 4x12 (Celestion Vintage 30 Dark)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 6, "Bogner Uberkab 4x12 (Celestion V30 + G12T-75 Mix)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 7, "Friedman 4x12 (Celestion Greenback + V30 Mix)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 8, "Fender '65 Twin 2x12 Open-Back (Jensen C12K)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 9, "Vox AC30 2x12 Open-Back (Celestion Alnico Blue)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 10, "Mesa Boogie 2x12 Horizontal (Celestion Vintage 30)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 11, "Roland JC-120 2x12 Open-Back (Clean Hi-Fi)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 12, "Fender '59 Bassman 4x10 Open-Back (Jensen P10R)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 13, "Fender Tweed Deluxe 1x12 Open-Back (Jensen P12Q)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 14, "Boutique 1x12 (Celestion Creamback G12M-65)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 15, "Ampeg SVT-810E 8x10 Fridge (Classic Rock Bass)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
    { 33, 16, "Aguilar / Ampeg 4x10 + Tweeter (Modern Bass)", { "Low Cut", "High Cut", "Level", "Align" }, 0x0F },
};

const OpenRigCatalogModel* openrig_catalog_find_model(uint8_t category, uint8_t model)
{
    for (size_t i = 0; i < (sizeof(k_models) / sizeof(k_models[0])); i++)
    {
        if ((k_models[i].category == category) && (k_models[i].model == model))
            return &k_models[i];
    }
    return NULL;
}

const char* openrig_catalog_category_name(uint8_t category)
{
    static const struct { uint8_t id; const char* name; } names[] = {
        { 1, "Gate" },
        { 2, "Compressor" },
        { 3, "Drive" },
        { 4, "EQ" },
        { 5, "Filter" },
        { 6, "Mod 1" },
        { 7, "Mod 2" },
        { 8, "Pitch" },
        { 9, "Delay" },
        { 10, "Reverb" },
        { 11, "Acoustic Sim" },
        { 12, "Audio Freeze" },
        { 13, "Boost / Fuzz" },
        { 14, "Feedbacker" },
        { 15, "Dynamic EQ" },
        { 32, "Amp" },
        { 33, "Cab" },
    };
    for (size_t i = 0; i < (sizeof(names) / sizeof(names[0])); i++)
    {
        if (names[i].id == category)
            return names[i].name;
    }
    return "Unknown";
}

const char* openrig_catalog_block_slot(uint8_t id)
{
    static const char* slots[14] = {
        "General 1",
        "General 2",
        "General 3",
        "Amp 1",
        "Amp 2",
        "General 4",
        "General 5",
        "General 6",
        "General 7",
        "General 8",
        "General 9",
        "General 10",
        "Cab 1",
        "Cab 2",
    };
    return (id < 14) ? slots[id] : "Unknown";
}
