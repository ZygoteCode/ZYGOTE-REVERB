#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

namespace zygote::presets
{
/** Versioned, human-readable preset files (docs/PRESETS.md).

    {
      "schema": "zygote-reverb-preset", "schemaVersion": 1,
      "name": "...", "category": "...", "description": "...", "intendedSource": "...",
      "intendedResult": "...", "limitations": "...", "author": "...", "version": "1.0.0",
      "parameters": { "<parameter id>": <value in the parameter's natural unit>, "algorithm": "<choice name>" }
    }

    Parameters missing from a file take their default value, so presets stay valid when new
    parameters are added. Unknown keys are ignored. Values are clamped by the parameter range.
    A user preset whose convolution source is "User IR File" also stores "irFile" (the path of the
    impulse response); factory presets use only the built-in synthetic IRs. */
struct PresetInfo
{
    juce::String key;          // "factory:<name>" or "user:<file name>"
    juce::String name, category, description, intendedSource, intendedResult, limitations;
    bool factory = false;
    juce::File file;           // user presets
    juce::String json;         // factory presets (embedded text)
    juce::String irFile;       // optional: user IR file of the convolution node
    int schemaVersion = 1;
    juce::StringArray tags;    // v0.5: "tags" of the file, else derived from its parameters (deriveTags)
};

inline constexpr const char* kSchemaName = "zygote-reverb-preset";
/** 1: v0.1 - v0.3 (no "engine" parameter: applied with the Classic 0.3 engine they were made with);
    2: v0.4 (its "Current" engine is applied as Classic 0.4); 3: v0.5 (likewise, Classic 0.5); 4: v0.6 (Classic 0.6);
    5: v0.7. */
inline constexpr int kSchemaVersion = 5;

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    /** Rescans the user folder (factory presets are read once from the binary). */
    void refresh();

    [[nodiscard]] const std::vector<PresetInfo>& getPresets() const noexcept { return presets; }
    [[nodiscard]] int getCurrentIndex() const;
    [[nodiscard]] juce::String getCurrentName() const;
    /** The name kept with the state (also without a manager: undo and A/B restore it). */
    static juce::String nameIn (const juce::AudioProcessorValueTreeState& state);
    static void setNameIn (juce::AudioProcessorValueTreeState& state, const juce::String& name);

    /** v0.5: whether the setting differs from the current preset (false without one). Session settings
        and the parameters kept by setKept() do not count. */
    [[nodiscard]] bool isModified();
    /** Parameters a preset leaves as they are (Wet Lock). */
    void setKept (const juce::StringArray& parameterIds) { kept = parameterIds; }
    /** A user preset that saveUser() with this name would replace. */
    [[nodiscard]] bool userPresetExists (const juce::String& name) const;

    /** Message thread only. Applies the preset as host-visible parameter changes. */
    bool load (int index);
    bool loadNext (int direction);
    juce::Result applyJson (const juce::String& jsonText, const juce::String& displayName);

    juce::Result saveUser (const juce::String& name, const juce::String& category, const juce::String& description);
    juce::Result renameUser (int index, const juce::String& newName);
    juce::Result duplicate (int index);
    juce::Result deleteUser (int index);

    void toggleFavourite (int index);
    [[nodiscard]] bool isFavourite (int index) const;

    /** Serialises the current parameter values as preset JSON. */
    [[nodiscard]] juce::String captureCurrent (const juce::String& name, const juce::String& category,
                                               const juce::String& description) const;

    /** Parses and validates preset text; on success fills info (without key/file). */
    static juce::Result parse (const juce::String& jsonText, PresetInfo& info, juce::var& parameters);
    /** v0.5: tags from the parameters and texts of a preset: space, decay length, colour, effects in
        use and the sources it is meant for (lower case, English). */
    static juce::StringArray deriveTags (const juce::var& parameters, const PresetInfo& info);
    /** v0.5 search: indices of the presets whose name, category, texts or tags contain every word of
        `query` and that carry every tag of `requiredTags`, in list order. */
    [[nodiscard]] std::vector<int> search (const juce::String& query, const juce::StringArray& requiredTags) const;
    /** The tags of all presets, most frequent first. */
    [[nodiscard]] juce::StringArray allTags() const;

    static juce::File getRootDirectory();
    static juce::File getUserPresetDirectory();

    /** Tests only: redirects user presets and favourites to another folder (empty = default). */
    static void setRootDirectoryOverride (const juce::File& folder);

    /** Hooks to the convolution node's user IR file (set by the processor). */
    std::function<juce::String()> getIrFile;
    std::function<void (const juce::String&)> setIrFile;

private:
    void loadFactoryPresets();
    void loadFavourites();
    void saveFavourites() const;
    void setCurrentName (const juce::String& name);
    /** Normalised value a preset gives a parameter (its default where the file says nothing usable). */
    static float valueFor (juce::RangedAudioParameter& parameter, const juce::var& parameters, int schemaVersion);
    /** Takes the current values as those of the current preset. */
    void takeReference();

    juce::AudioProcessorValueTreeState& state;
    std::vector<PresetInfo> factory, presets;
    juce::StringArray favourites, kept;
    std::vector<float> reference; // normalised values of the preset `referenceName`, parameter order
    juce::String referenceName;
};

} // namespace zygote::presets
