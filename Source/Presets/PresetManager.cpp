#include "Presets/PresetManager.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "Plugin/ParameterLayout.h"

#if __has_include(<ZygoteFactoryPresets.h>)
 #include <ZygoteFactoryPresets.h>
 #define ZYGOTE_HAS_FACTORY_PRESETS 1
#else
 #define ZYGOTE_HAS_FACTORY_PRESETS 0
#endif

namespace zygote::presets
{
namespace
{
    constexpr const char* kPresetNameProperty = "presetName";

    bool isUserFile (const juce::File& f) { return f.hasFileExtension ("json") && ! f.getFileName().startsWithChar ('.'); }

    juce::String sanitiseFileName (const juce::String& name)
    {
        return juce::File::createLegalFileName (name.trim()).replaceCharacter (' ', '_');
    }
} // namespace

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : state (s)
{
    loadFactoryPresets();
    loadFavourites();
    refresh();
}

namespace
{
    juce::File& rootOverride()
    {
        static juce::File folder;
        return folder;
    }
} // namespace

void PresetManager::setRootDirectoryOverride (const juce::File& folder)
{
    rootOverride() = folder;
}

juce::File PresetManager::getRootDirectory()
{
    if (rootOverride() != juce::File())
        return rootOverride();
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ZYGOTE REVERB");
}

juce::File PresetManager::getUserPresetDirectory()
{
    return getRootDirectory().getChildFile ("Presets").getChildFile ("User");
}

//==================================================================================================
juce::Result PresetManager::parse (const juce::String& text, PresetInfo& info, juce::var& parameters)
{
    juce::var root;
    const auto result = juce::JSON::parse (text, root);
    if (result.failed())
        return juce::Result::fail ("invalid JSON: " + result.getErrorMessage());
    if (! root.isObject())
        return juce::Result::fail ("the preset is not a JSON object");
    if (root["schema"].toString() != kSchemaName)
        return juce::Result::fail ("not a ZYGOTE REVERB preset");
    if ((int) root["schemaVersion"] > kSchemaVersion)
        return juce::Result::fail ("preset written by a newer version of ZYGOTE REVERB");
    if (root["name"].toString().trim().isEmpty())
        return juce::Result::fail ("the preset has no name");
    if (! root["parameters"].isObject())
        return juce::Result::fail ("the preset has no parameters object");

    info.name           = root["name"].toString().trim();
    info.category       = root["category"].toString().trim();
    info.description    = root["description"].toString();
    info.intendedSource = root["intendedSource"].toString();
    info.intendedResult = root["intendedResult"].toString();
    info.limitations    = root["limitations"].toString();
    info.irFile         = root["irFile"].toString();
    info.schemaVersion  = (int) root["schemaVersion"];
    if (info.category.isEmpty())
        info.category = "User";
    parameters = root["parameters"];
    info.tags.clear();
    if (const auto* list = root["tags"].getArray())
        for (const auto& t : *list)
            if (const auto s = t.toString().trim().toLowerCase(); s.isNotEmpty())
                info.tags.addIfNotAlreadyThere (s);
    if (info.tags.isEmpty())
        info.tags = deriveTags (parameters, info);
    return juce::Result::ok();
}

juce::StringArray PresetManager::deriveTags (const juce::var& p, const PresetInfo& info)
{
    juce::StringArray tags;
    auto number = [&p] (const char* id, double fallback) {
        const auto v = p[id];
        return v.isVoid() ? fallback : (double) v;
    };
    auto flag = [&p] (const char* id, bool fallback = false) {
        const auto v = p[id];
        return v.isVoid() ? fallback : (v.isBool() ? (bool) v : (double) v >= 0.5);
    };
    // Space: the algorithm (name or index) of the reverb nodes, the source of the convolution.
    static const char* const kAlgorithms[] = { "room", "chamber", "hall", "cathedral", "plate", "ambience" };
    const bool tail = flag ("onLate", true), convolution = flag ("onConv");
    const auto algorithm = p["algorithm"];
    if (tail || flag ("onEarly", true))
    {
        if (algorithm.isString())
            tags.add (algorithm.toString().toLowerCase());
        else if (! algorithm.isVoid())
            tags.add (kAlgorithms[juce::jlimit (0, 5, (int) algorithm)]);
    }
    const auto source = p["convSource"].toString().toLowerCase();
    if (convolution)
        for (const char* kind : { "room", "chamber", "hall", "cathedral", "plate", "spring" })
            if (source.contains (kind))
                tags.addIfNotAlreadyThere (kind);
    // Length of the longest tail in use, colour.
    double decay = tail ? number ("decay", 2.5) : 0.0;
    if (convolution && source.contains ("spring"))
        decay = std::max (decay, number ("sprDecay", 2.2));
    if (convolution && source.contains ("physical plate"))
        decay = std::max (decay, number ("plDecay", 3.5));
    if (decay > 0.0)
        tags.add (decay < 1.2 ? "short" : (decay <= 3.5 ? "medium" : (decay <= 8.0 ? "long" : "huge")));
    const double high = number ("highDecay", 0.55), cut = number ("wetHighCut", 20000.0);
    if (high >= 0.8 && cut >= 12000.0)
        tags.add ("bright");
    else if (high <= 0.4 || cut <= 6000.0)
        tags.add ("dark");
    // Effects in use.
    if (flag ("onDelay") || flag ("onPingPong"))
        tags.add ("delay");
    if (flag ("onChorus"))
        tags.add ("chorus");
    if (flag ("onFlanger"))
        tags.add ("flanger");
    if (convolution)
        tags.add ("convolution");
    if (number ("shimAmount", 0.0) > 0.0)
        tags.add ("shimmer");
    if (flag ("gateOn"))
        tags.add ("gated");
    if (flag ("vinOn"))
        tags.add ("vintage");
    if (flag ("freeze"))
        tags.add ("freeze");
    if (flag ("dlyReverse"))
        tags.add ("reverse");
    bool matrix = false; // any slot of the modulation matrix in use
    for (int s = 1; s <= 6; ++s)
    {
        const auto slot = "mod" + juce::String (s);
        const auto from = p[juce::Identifier (slot + "Src")];
        matrix = matrix || (! from.isVoid() && from.toString() != "Off" && from.toString() != "0" && number ((slot + "Amt").toRawUTF8(), 0.0) != 0.0);
    }
    if (matrix || (tail && (number ("modulation", 30.0) >= 60.0 || number ("motion", 0.0) >= 40.0)))
        tags.add ("modulated");
    // Sources it is meant for (from its own texts).
    const auto text = (info.intendedSource + " " + info.intendedResult + " " + info.description + " " + info.name).toLowerCase();
    struct Word { const char* tag; std::initializer_list<const char*> words; };
    static const Word kWords[] = { { "vocals", { "vocal", "voice", "singer" } },
                                   { "drums", { "drum", "snare", "kick", "percussion", "toms" } },
                                   { "guitar", { "guitar" } },
                                   { "keys", { "piano", "keys", "organ", "rhodes" } },
                                   { "synth", { "synth", "pad" } },
                                   { "orchestral", { "string", "orchestra", "brass", "choir" } },
                                   { "speech", { "dialogue", "podcast", "speech", "spoken" } },
                                   { "mix", { "mix bus", "master", "full mix" } } };
    for (const auto& w : kWords)
        for (const char* k : w.words)
            if (text.contains (k))
            {
                tags.addIfNotAlreadyThere (w.tag);
                break;
            }
    return tags;
}

std::vector<int> PresetManager::search (const juce::String& query, const juce::StringArray& requiredTags) const
{
    juce::StringArray words;
    words.addTokens (query.toLowerCase(), " ,;", "\"");
    words.removeEmptyStrings();
    std::vector<int> out;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        const auto& p = presets[(std::size_t) i];
        bool ok = true;
        for (const auto& t : requiredTags)
            ok = ok && p.tags.contains (t);
        const auto haystack = (p.name + " " + p.category + " " + p.description + " " + p.intendedSource + " " + p.intendedResult + " "
                               + p.tags.joinIntoString (" ")).toLowerCase();
        for (const auto& w : words)
            ok = ok && haystack.contains (w);
        if (ok)
            out.push_back (i);
    }
    return out;
}

juce::StringArray PresetManager::allTags() const
{
    std::map<juce::String, int> count;
    for (const auto& p : presets)
        for (const auto& t : p.tags)
            ++count[t];
    std::vector<std::pair<juce::String, int>> sorted (count.begin(), count.end());
    std::stable_sort (sorted.begin(), sorted.end(), [] (const auto& a, const auto& b) { return a.second > b.second; });
    juce::StringArray out;
    for (const auto& [t, n] : sorted)
        out.add (t);
    return out;
}

void PresetManager::loadFactoryPresets()
{
    factory.clear();
#if ZYGOTE_HAS_FACTORY_PRESETS
    for (int i = 0; i < ZygoteFactoryPresets::namedResourceListSize; ++i)
    {
        int size = 0;
        const char* data = ZygoteFactoryPresets::getNamedResource (ZygoteFactoryPresets::namedResourceList[i], size);
        if (data == nullptr || size <= 0)
            continue;
        PresetInfo info;
        juce::var params;
        info.json = juce::String::fromUTF8 (data, size);
        if (parse (info.json, info, params).failed())
        {
            jassertfalse; // factory presets are validated by the test suite
            continue;
        }
        info.factory = true;
        info.key = "factory:" + info.name;
        factory.push_back (std::move (info));
    }
    std::stable_sort (factory.begin(), factory.end(), [] (const PresetInfo& a, const PresetInfo& b) {
        return a.category != b.category ? a.category < b.category : a.name < b.name;
    });
#endif
}

void PresetManager::refresh()
{
    presets = factory;
    const auto dir = getUserPresetDirectory();
    if (dir.isDirectory())
    {
        auto files = dir.findChildFiles (juce::File::findFiles, false, "*.json");
        files.sort();
        for (const auto& f : files)
        {
            if (! isUserFile (f))
                continue;
            PresetInfo info;
            juce::var params;
            if (parse (f.loadFileAsString(), info, params).failed())
                continue; // unreadable user files are skipped, never deleted
            info.factory = false;
            info.file = f;
            info.key = "user:" + f.getFileName();
            presets.push_back (std::move (info));
        }
    }
}

//==================================================================================================
juce::Result PresetManager::applyJson (const juce::String& text, const juce::String& displayName)
{
    PresetInfo info;
    juce::var params;
    const auto result = parse (text, info, params);
    if (result.failed())
        return result;

    // Every parameter is set: values missing from the file revert to defaults, so a preset
    // always produces the same sound regardless of the previous state.
    for (auto* p : state.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (ranged == nullptr || zygote::reverb::plugin::isExcludedFromPresets (ranged->getParameterID()) || kept.contains (ranged->getParameterID()))
            continue;
        ranged->beginChangeGesture();
        ranged->setValueNotifyingHost (valueFor (*ranged, params, info.schemaVersion));
        ranged->endChangeGesture();
    }
    if (info.irFile.isNotEmpty() && setIrFile)
        setIrFile (info.irFile);
    setCurrentName (displayName.isNotEmpty() ? displayName : info.name);
    takeReference();
    return juce::Result::ok();
}

float PresetManager::valueFor (juce::RangedAudioParameter& parameter, const juce::var& params, int schemaVersion)
{
    const auto pid = parameter.getParameterID();
    const auto value = params[juce::Identifier (pid)];
    auto missing = [&] { // also for a value that cannot be read
        float earlier = 0.0f; // the engine of its version, and the defaults of v0.5 where they have changed
        return zygote::reverb::plugin::earlierDefault (pid, schemaVersion, earlier) ? parameter.convertTo0to1 (earlier) : parameter.getDefaultValue();
    };
    if (value.isVoid())
        return missing();
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&parameter); choice != nullptr && value.isString())
    {
        // Choices (algorithm, modes, shapes) are stored by name, which is robust to reordering.
        int index = choice->choices.indexOf (value.toString(), true);
        if (schemaVersion >= 2 && schemaVersion < kSchemaVersion && pid == "engine" && index == 0)
            index = schemaVersion; // "Current" of v0.4, v0.5 or v0.6: applied with the Classic engine of that version, so it sounds as it did
        return index >= 0 ? parameter.convertTo0to1 ((float) index) : missing();
    }
    if (value.isBool())
        return (bool) value ? 1.0f : 0.0f;
    const double plain = (double) value;
    if (! std::isfinite (plain)) // (the text "nan" is a number to JUCE)
        return missing();
    if (pid == "engine" && plain < 0.5) // "Current" as a number (written by hand): of the version of the file
        return parameter.convertTo0to1 (schemaVersion >= 1 && schemaVersion < kSchemaVersion ? (float) schemaVersion : 0.0f);
    const auto range = parameter.getNormalisableRange();
    return parameter.convertTo0to1 (juce::jlimit (range.start, range.end, (float) plain));
}

void PresetManager::takeReference()
{
    reference.clear();
    for (auto* p : state.processor.getParameters())
        reference.push_back (p->getValue());
    referenceName = getCurrentName();
}

bool PresetManager::isModified()
{
    const auto name = getCurrentName();
    if (name.isEmpty())
        return false;
    const auto& list = state.processor.getParameters();
    if (name != referenceName || (int) reference.size() != list.size())
    {
        // The name came with a session, an undo or an A/B switch: compare with the preset itself.
        takeReference();
        if (const int index = getCurrentIndex(); index >= 0)
        {
            const auto& p = presets[(size_t) index];
            PresetInfo info;
            juce::var params;
            if (parse (p.factory ? p.json : p.file.loadFileAsString(), info, params).wasOk())
                for (int i = 0; i < list.size(); ++i)
                    if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (list[i]))
                        reference[(size_t) i] = valueFor (*ranged, params, info.schemaVersion);
        }
    }
    for (int i = 0; i < list.size(); ++i)
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (list[i]);
        if (ranged == nullptr || std::abs (ranged->getValue() - reference[(size_t) i]) <= 1.0e-6f
            || zygote::reverb::plugin::isExcludedFromPresets (ranged->getParameterID()) || kept.contains (ranged->getParameterID()))
            continue;
        // Preset files hold three decimals: a smaller difference is no change.
        const auto range = ranged->getNormalisableRange();
        const double difference = std::abs ((double) ranged->convertFrom0to1 (ranged->getValue()) - ranged->convertFrom0to1 (reference[(size_t) i]));
        if (difference > std::max (0.00051, 1.0e-5 * (double) (range.end - range.start)))
            return true;
    }
    return false;
}

bool PresetManager::userPresetExists (const juce::String& name) const
{
    return name.trim().isNotEmpty() && getUserPresetDirectory().getChildFile (sanitiseFileName (name) + ".json").existsAsFile();
}

bool PresetManager::load (int index)
{
    if (index < 0 || index >= (int) presets.size())
        return false;
    const auto& p = presets[(size_t) index];
    const auto text = p.factory ? p.json : p.file.loadFileAsString();
    return applyJson (text, p.name).wasOk();
}

bool PresetManager::loadNext (int direction)
{
    if (presets.empty())
        return false;
    const int n = (int) presets.size();
    const int current = getCurrentIndex();
    const int next = current < 0 ? (direction > 0 ? 0 : n - 1) : ((current + direction) % n + n) % n;
    return load (next);
}

int PresetManager::getCurrentIndex() const
{
    const auto name = getCurrentName();
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].name == name)
            return (int) i;
    return -1;
}

juce::String PresetManager::nameIn (const juce::AudioProcessorValueTreeState& s) { return s.state.getProperty (kPresetNameProperty).toString(); }
void PresetManager::setNameIn (juce::AudioProcessorValueTreeState& s, const juce::String& name) { s.state.setProperty (kPresetNameProperty, name, nullptr); }

juce::String PresetManager::getCurrentName() const { return nameIn (state); }
void PresetManager::setCurrentName (const juce::String& name) { setNameIn (state, name); }

//==================================================================================================
juce::String PresetManager::captureCurrent (const juce::String& name, const juce::String& category,
                                            const juce::String& description) const
{
    auto* parameters = new juce::DynamicObject();
    for (auto* p : state.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (ranged == nullptr || zygote::reverb::plugin::isExcludedFromPresets (ranged->getParameterID()))
            continue;
        const auto pid = ranged->getParameterID();
        const float value = ranged->convertFrom0to1 (ranged->getValue());
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (ranged))
            parameters->setProperty (pid, choice->getCurrentChoiceName());
        else if (dynamic_cast<juce::AudioParameterBool*> (ranged) != nullptr)
            parameters->setProperty (pid, value >= 0.5f);
        else
            parameters->setProperty (pid, std::round ((double) value * 1000.0) / 1000.0);
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("schema", kSchemaName);
    root->setProperty ("schemaVersion", kSchemaVersion);
    root->setProperty ("name", name);
    root->setProperty ("category", category.isNotEmpty() ? category : juce::String ("User"));
    root->setProperty ("description", description);
    root->setProperty ("intendedSource", "");
    root->setProperty ("intendedResult", "");
    root->setProperty ("limitations", "");
    root->setProperty ("author", "User");
    root->setProperty ("version", "1.0.0");
    root->setProperty ("parameters", juce::var (parameters));
    auto usesFile = [this] (const char* id) { // choice 0 of both IR sources is the user's file
        const auto* source = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id));
        return source != nullptr && source->getIndex() == 0;
    };
    const auto* morph = state.getRawParameterValue ("convMorph");
    if (getIrFile && (usesFile ("convSource") || (usesFile ("convSourceB") && morph != nullptr && morph->load() > 0.0f)))
        if (const auto file = getIrFile(); file.isNotEmpty())
            root->setProperty ("irFile", file);
    return juce::JSON::toString (juce::var (root), false);
}

juce::Result PresetManager::saveUser (const juce::String& name, const juce::String& category, const juce::String& description)
{
    if (name.trim().isEmpty())
        return juce::Result::fail ("Please enter a preset name.");
    const auto dir = getUserPresetDirectory();
    if (! dir.isDirectory() && ! dir.createDirectory())
        return juce::Result::fail ("Cannot create " + dir.getFullPathName());
    const auto file = dir.getChildFile (sanitiseFileName (name) + ".json");
    if (! file.replaceWithText (captureCurrent (name.trim(), category, description)))
        return juce::Result::fail ("Cannot write " + file.getFullPathName());
    refresh();
    setCurrentName (name.trim());
    takeReference();
    return juce::Result::ok();
}

juce::Result PresetManager::renameUser (int index, const juce::String& newName)
{
    if (index < 0 || index >= (int) presets.size() || presets[(size_t) index].factory)
        return juce::Result::fail ("Only user presets can be renamed.");
    if (newName.trim().isEmpty())
        return juce::Result::fail ("Please enter a preset name.");
    const auto& p = presets[(size_t) index];
    juce::var root;
    if (juce::JSON::parse (p.file.loadFileAsString(), root).failed() || ! root.isObject())
        return juce::Result::fail ("The preset file cannot be read.");
    root.getDynamicObject()->setProperty ("name", newName.trim());
    const auto target = p.file.getSiblingFile (sanitiseFileName (newName) + ".json");
    if (target != p.file && target.exists())
        return juce::Result::fail ("A preset with this name already exists.");
    if (! target.replaceWithText (juce::JSON::toString (root, false)))
        return juce::Result::fail ("Cannot write " + target.getFullPathName());
    if (target != p.file)
        p.file.deleteFile();
    const auto oldName = p.name;
    const bool wasCurrent = getCurrentName() == oldName;
    const int favouriteIndex = favourites.indexOf (p.key);
    if (favouriteIndex >= 0)
    {
        favourites.set (favouriteIndex, "user:" + target.getFileName());
        saveFavourites();
    }
    refresh();
    if (wasCurrent)
    {
        setCurrentName (newName.trim());
        if (referenceName == oldName)
            referenceName = newName.trim(); // the same preset under another name
    }
    return juce::Result::ok();
}

juce::Result PresetManager::duplicate (int index)
{
    if (index < 0 || index >= (int) presets.size())
        return juce::Result::fail ("No preset selected.");
    const auto& p = presets[(size_t) index];
    juce::var root;
    if (juce::JSON::parse (p.factory ? p.json : p.file.loadFileAsString(), root).failed() || ! root.isObject())
        return juce::Result::fail ("The preset cannot be read.");
    const auto dir = getUserPresetDirectory();
    if (! dir.isDirectory() && ! dir.createDirectory())
        return juce::Result::fail ("Cannot create " + dir.getFullPathName());
    juce::String name = p.name + " (copy)";
    for (int n = 2; dir.getChildFile (sanitiseFileName (name) + ".json").exists(); ++n)
        name = p.name + " (copy " + juce::String (n) + ")";
    root.getDynamicObject()->setProperty ("name", name);
    root.getDynamicObject()->setProperty ("author", "User");
    if (! dir.getChildFile (sanitiseFileName (name) + ".json").replaceWithText (juce::JSON::toString (root, false)))
        return juce::Result::fail ("Cannot write the copy.");
    refresh();
    return juce::Result::ok();
}

juce::Result PresetManager::deleteUser (int index)
{
    if (index < 0 || index >= (int) presets.size() || presets[(size_t) index].factory)
        return juce::Result::fail ("Factory presets cannot be deleted.");
    const auto p = presets[(size_t) index];
    // Moved to the recycle bin where the platform supports it, so a deletion can be undone.
    // (With a test folder override the file is removed directly, keeping the bin clean.)
    const bool useTrash = rootOverride() == juce::File();
    if (! (useTrash && p.file.moveToTrash()) && ! p.file.deleteFile())
        return juce::Result::fail ("Cannot delete " + p.file.getFullPathName());
    favourites.removeString (p.key);
    saveFavourites();
    refresh();
    return juce::Result::ok();
}

//==================================================================================================
void PresetManager::loadFavourites()
{
    favourites.clear();
    const auto f = getRootDirectory().getChildFile ("favorites.json");
    juce::var v;
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk() && v.isArray())
        for (const auto& item : *v.getArray())
            favourites.addIfNotAlreadyThere (item.toString());
}

void PresetManager::saveFavourites() const
{
    const auto root = getRootDirectory();
    if (! root.isDirectory() && ! root.createDirectory())
        return;
    juce::Array<juce::var> list;
    for (const auto& k : favourites)
        list.add (k);
    root.getChildFile ("favorites.json").replaceWithText (juce::JSON::toString (juce::var (list), false));
}

void PresetManager::toggleFavourite (int index)
{
    if (index < 0 || index >= (int) presets.size())
        return;
    const auto& key = presets[(size_t) index].key;
    if (favourites.contains (key))
        favourites.removeString (key);
    else
        favourites.add (key);
    saveFavourites();
}

bool PresetManager::isFavourite (int index) const
{
    return index >= 0 && index < (int) presets.size() && favourites.contains (presets[(size_t) index].key);
}

} // namespace zygote::presets
