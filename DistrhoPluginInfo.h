#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

// working name; the final one is still to be picked
#define DISTRHO_PLUGIN_BRAND   "plebdui"
#define DISTRHO_PLUGIN_NAME    "Hyperroom"
#define DISTRHO_PLUGIN_URI     "https://github.com/plebdui/hyperroom"
#define DISTRHO_PLUGIN_CLAP_ID "io.github.plebdui.hyperroom"

#define DISTRHO_PLUGIN_BRAND_ID  Pleb
#define DISTRHO_PLUGIN_UNIQUE_ID HyRm

#define DISTRHO_PLUGIN_HAS_UI             1
#define DISTRHO_PLUGIN_IS_RT_SAFE         1
#define DISTRHO_PLUGIN_NUM_INPUTS         2
#define DISTRHO_PLUGIN_NUM_OUTPUTS        2
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1   // the window reads the live shape, spin and levels straight from the plugin
#define DISTRHO_PLUGIN_WANT_TIMEPOS       1   // LFO SYNC
#define DISTRHO_PLUGIN_WANT_PROGRAMS      1   // the factory presets, in the host's preset menu too
#define DISTRHO_UI_USE_NANOVG             1
#define DISTRHO_UI_USER_RESIZABLE         0
#define DISTRHO_PLUGIN_VST3_CATEGORIES    "Fx|Reverb"
#define DISTRHO_PLUGIN_CLAP_FEATURES      "audio-effect", "reverb", "stereo"

#endif
