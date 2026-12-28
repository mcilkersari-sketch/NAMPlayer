#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <vector>

struct NamLibraryItem
{
    juce::String name;      // Display name (filename without .nam)
    juce::String folder;    // Category / subfolder name
    juce::String filePath;  // Full path inside %APPDATA%/NAMPlayer/Library/...
    juce::String sha256;    // Deduplication hash
    bool favorite = false;

    // Head-only vs Full-Rig detection & remembered per-NAM IR state
    bool isHeadOnly = false;
    bool irEnabled = false;
    juce::String irPath;    // Remembered .wav IR path when irEnabled is true
};

class NamLibrary
{
public:
    NamLibrary()
    {
        load();
    }

    static juce::File getRootDir()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("NAMPlayer");
        if (! dir.exists())
            dir.createDirectory();
        return dir;
    }

    static juce::File getLibraryDir()
    {
        auto dir = getRootDir().getChildFile ("Library");
        if (! dir.exists())
            dir.createDirectory();
        return dir;
    }

    static juce::File getIndexFile()
    {
        return getRootDir().getChildFile ("library.json");
    }

    static bool detectHeadOnly (const juce::String& name,
                                const juce::String& folder,
                                const juce::String& jsonText)
    {
        // 1. Check optional NAM JSON metadata first
        if (jsonText.isNotEmpty())
        {
            const auto parsed = juce::JSON::parse (jsonText);
            if (auto* root = parsed.getDynamicObject())
            {
                if (auto* meta = root->getProperty ("metadata").getDynamicObject())
                {
                    const auto gearType = meta->getProperty ("gear_type").toString().toLowerCase().trim();
                    if (gearType.contains ("full") || gearType.contains ("rig"))
                        return false;
                    if (gearType == "amp" || gearType == "head" || gearType.contains ("amp_only") || gearType.contains ("head_only"))
                        return true;
                }
            }
        }

        // 2. Fallback to folder / filename keywords
        const juce::String combined = (folder + " " + name).toLowerCase();
        if (combined.contains ("fullrig") || combined.contains ("full_rig") || combined.contains ("full-rig")
            || combined.contains ("full rig") || combined.contains ("amp+cab") || combined.contains ("amp_cab")
            || combined.contains ("amp-cab"))
            return false;

        if (combined.contains ("head") || combined.contains ("nocab") || combined.contains ("no_cab")
            || combined.contains ("no-cab") || combined.contains ("no cab")
            || combined.contains ("amponly") || combined.contains ("amp_only") || combined.contains ("amp-only")
            || combined.contains ("di_amp") || combined.contains ("di-amp"))
            return true;

        return false;
    }

    void load()
    {
        items.clear();
        auto idxFile = getIndexFile();
        if (! idxFile.existsAsFile())
            return;

        auto parsed = juce::JSON::parse (idxFile.loadFileAsString());
        if (auto* arr = parsed.getArray())
        {
            for (const auto& v : *arr)
            {
                if (auto* obj = v.getDynamicObject())
                {
                    NamLibraryItem it;
                    it.name       = obj->getProperty ("name").toString();
                    it.folder     = obj->getProperty ("folder").toString();
                    it.filePath   = obj->getProperty ("filePath").toString();
                    it.sha256     = obj->getProperty ("sha256").toString();
                    it.favorite   = static_cast<bool> (obj->getProperty ("favorite"));
                    it.irPath     = obj->getProperty ("irPath").toString();

                    if (it.folder.isEmpty())
                        it.folder = "General";

                    if (obj->hasProperty ("isHeadOnly"))
                        it.isHeadOnly = static_cast<bool> (obj->getProperty ("isHeadOnly"));
                    else
                        it.isHeadOnly = detectHeadOnly (it.name, it.folder, {});

                    if (obj->hasProperty ("irEnabled"))
                        it.irEnabled = static_cast<bool> (obj->getProperty ("irEnabled"));
                    else
                        it.irEnabled = it.isHeadOnly;

                    if (it.filePath.isNotEmpty() && juce::File (it.filePath).existsAsFile())
                        items.push_back (it);
                }
            }
        }
        sortItems();
    }

    void save() const
    {
        juce::Array<juce::var> arr;
        for (const auto& it : items)
        {
            auto* obj = new juce::DynamicObject();
            obj->setProperty ("name",       it.name);
            obj->setProperty ("folder",     it.folder);
            obj->setProperty ("filePath",   it.filePath);
            obj->setProperty ("sha256",     it.sha256);
            obj->setProperty ("favorite",   it.favorite);
            obj->setProperty ("isHeadOnly", it.isHeadOnly);
            obj->setProperty ("irEnabled",  it.irEnabled);
            obj->setProperty ("irPath",     it.irPath);
            arr.add (juce::var (obj));
        }
        getIndexFile().replaceWithText (juce::JSON::toString (juce::var (arr), false));
    }

    int importPaths (const juce::StringArray& paths, const juce::String& forcedFolder = {})
    {
        int added = 0;
        for (const auto& p : paths)
        {
            juce::File f (p);
            if (f.isDirectory())
            {
                const juce::String folderName = forcedFolder.isNotEmpty()
                                                    ? sanitizeFolder (forcedFolder)
                                                    : sanitizeFolder (f.getFileName());
                juce::Array<juce::File> found;
                f.findChildFiles (found, juce::File::findFiles, true, "*.nam");
                for (const auto& sub : found)
                {
                    juce::String cat = folderName;
                    if (sub.getParentDirectory() != f)
                        cat = sanitizeFolder (sub.getParentDirectory().getFileName());
                    if (importSingleFile (sub, cat))
                        ++added;
                }
            }
            else if (f.existsAsFile() && f.hasFileExtension (".nam"))
            {
                const juce::String cat = forcedFolder.isNotEmpty()
                                             ? sanitizeFolder (forcedFolder)
                                             : "General";
                if (importSingleFile (f, cat))
                    ++added;
            }
        }

        if (added > 0)
        {
            sortItems();
            save();
        }
        return added;
    }

    const NamLibraryItem* findByPath (const juce::String& filePath) const
    {
        for (const auto& it : items)
            if (it.filePath == filePath)
                return &it;
        return nullptr;
    }

    bool toggleFavoriteByPath (const juce::String& filePath)
    {
        for (auto& it : items)
        {
            if (it.filePath == filePath)
            {
                it.favorite = ! it.favorite;
                save();
                return it.favorite;
            }
        }
        return false;
    }

    bool setIrStateForPath (const juce::String& filePath, bool enabled, const juce::String& irFilePath)
    {
        for (auto& it : items)
        {
            if (it.filePath == filePath)
            {
                it.irEnabled = enabled;
                if (irFilePath.isNotEmpty())
                    it.irPath = irFilePath;
                save();
                return true;
            }
        }
        return false;
    }

    bool toggleHeadOnlyByPath (const juce::String& filePath)
    {
        for (auto& it : items)
        {
            if (it.filePath == filePath)
            {
                it.isHeadOnly = ! it.isHeadOnly;
                it.irEnabled = it.isHeadOnly;
                save();
                return it.isHeadOnly;
            }
        }
        return false;
    }

    bool deleteByPath (const juce::String& filePath)
    {
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (items[i].filePath == filePath)
            {
                juce::File f (items[i].filePath);
                if (f.existsAsFile() && f.isAChildOf (getLibraryDir()))
                    f.deleteFile();
                items.erase (items.begin() + static_cast<ptrdiff_t> (i));
                save();
                return true;
            }
        }
        return false;
    }

    juce::StringArray getFolders() const
    {
        juce::StringArray folders;
        for (const auto& it : items)
            if (it.folder.isNotEmpty() && ! folders.contains (it.folder))
                folders.add (it.folder);
        folders.sort (true);
        return folders;
    }

    // folderFilter: "" = All, "__FAV__" = Favorites, "__HEAD__" = Head-Only, "__FULL__" = Full Rig, else exact folder
    std::vector<NamLibraryItem> getFiltered (const juce::String& folderFilter,
                                             const juce::String& searchText) const
    {
        std::vector<NamLibraryItem> out;
        const juce::String q = searchText.trim().toLowerCase();

        for (const auto& it : items)
        {
            if (folderFilter == "__FAV__" && ! it.favorite)
                continue;
            if (folderFilter == "__HEAD__" && ! it.isHeadOnly)
                continue;
            if (folderFilter == "__FULL__" && it.isHeadOnly)
                continue;
            if (folderFilter.isNotEmpty()
                && folderFilter != "__FAV__"
                && folderFilter != "__HEAD__"
                && folderFilter != "__FULL__"
                && it.folder != folderFilter)
                continue;
            if (q.isNotEmpty()
                && ! it.name.toLowerCase().contains (q)
                && ! it.folder.toLowerCase().contains (q))
                continue;
            out.push_back (it);
        }
        return out;
    }

    int getTotalCount() const noexcept { return static_cast<int> (items.size()); }

private:
    static juce::String sanitizeFolder (const juce::String& raw)
    {
        auto s = raw.trim();
        if (s.isEmpty()) return "General";
        s = s.replaceCharacters ("\\/:*?\"<>|", "_________");
        return s.substring (0, 64);
    }

    bool importSingleFile (const juce::File& src, const juce::String& folder)
    {
        if (! src.existsAsFile()) return false;

        juce::MemoryBlock mb;
        if (! src.loadFileAsData (mb) || mb.getSize() == 0)
            return false;

        const juce::String hash = juce::SHA256 (mb).toHexString();
        for (const auto& existing : items)
            if (existing.sha256 == hash)
                return false;

        const juce::String safeFolder = sanitizeFolder (folder);
        auto destDir = getLibraryDir().getChildFile (safeFolder);
        if (! destDir.exists())
            destDir.createDirectory();

        auto destFile = destDir.getChildFile (src.getFileName());
        if (destFile.existsAsFile())
            destFile = destDir.getNonexistentChildFile (src.getFileNameWithoutExtension(), ".nam", false);

        if (! destFile.replaceWithData (mb.getData(), mb.getSize()))
            return false;

        const juce::String jsonText = juce::String::fromUTF8 (static_cast<const char*> (mb.getData()),
                                                              static_cast<int> (juce::jmin<size_t> (mb.getSize(), 65536)));
        const bool headOnly = detectHeadOnly (src.getFileNameWithoutExtension(), safeFolder, jsonText);

        NamLibraryItem it;
        it.name       = src.getFileNameWithoutExtension();
        it.folder     = safeFolder;
        it.filePath   = destFile.getFullPathName();
        it.sha256     = hash;
        it.favorite   = false;
        it.isHeadOnly = headOnly;
        it.irEnabled  = headOnly;
        items.push_back (it);
        return true;
    }

    void sortItems()
    {
        std::sort (items.begin(), items.end(), [] (const NamLibraryItem& a, const NamLibraryItem& b)
        {
            const int fc = a.folder.compareIgnoreCase (b.folder);
            if (fc != 0) return fc < 0;
            return a.name.compareIgnoreCase (b.name) < 0;
        });
    }

    std::vector<NamLibraryItem> items;
};

// =========================================================================
// Foldered Cabinet IR Library (%APPDATA%/NAMPlayer/IRs + ir_library.json)
// =========================================================================
struct IrLibraryItem
{
    juce::String name;
    juce::String folder;
    juce::String filePath;
    juce::String sha256;
};

class IrLibrary
{
public:
    IrLibrary()
    {
        load();
    }

    static juce::File getLibraryDir()
    {
        auto dir = NamLibrary::getRootDir().getChildFile ("IRs");
        if (! dir.exists())
            dir.createDirectory();
        return dir;
    }

    static juce::File getIndexFile()
    {
        return NamLibrary::getRootDir().getChildFile ("ir_library.json");
    }

    void load()
    {
        items.clear();
        auto idxFile = getIndexFile();
        if (! idxFile.existsAsFile())
            return;

        auto parsed = juce::JSON::parse (idxFile.loadFileAsString());
        if (auto* arr = parsed.getArray())
        {
            for (const auto& v : *arr)
            {
                if (auto* obj = v.getDynamicObject())
                {
                    IrLibraryItem it;
                    it.name     = obj->getProperty ("name").toString();
                    it.folder   = obj->getProperty ("folder").toString();
                    it.filePath = obj->getProperty ("filePath").toString();
                    it.sha256   = obj->getProperty ("sha256").toString();

                    if (it.folder.isEmpty())
                        it.folder = "General";

                    if (it.filePath.isNotEmpty() && juce::File (it.filePath).existsAsFile())
                        items.push_back (it);
                }
            }
        }
        sortItems();
    }

    void save() const
    {
        juce::Array<juce::var> arr;
        for (const auto& it : items)
        {
            auto* obj = new juce::DynamicObject();
            obj->setProperty ("name",     it.name);
            obj->setProperty ("folder",   it.folder);
            obj->setProperty ("filePath", it.filePath);
            obj->setProperty ("sha256",   it.sha256);
            arr.add (juce::var (obj));
        }
        getIndexFile().replaceWithText (juce::JSON::toString (juce::var (arr), false));
    }

    int importPaths (const juce::StringArray& paths, const juce::String& forcedFolder = {})
    {
        int added = 0;
        for (const auto& p : paths)
        {
            juce::File f (p);
            if (f.isDirectory())
            {
                const juce::String folderName = forcedFolder.isNotEmpty()
                                                    ? sanitizeFolder (forcedFolder)
                                                    : sanitizeFolder (f.getFileName());
                juce::Array<juce::File> found;
                f.findChildFiles (found, juce::File::findFiles, true, "*.wav");
                for (const auto& sub : found)
                {
                    juce::String cat = folderName;
                    if (sub.getParentDirectory() != f)
                        cat = sanitizeFolder (sub.getParentDirectory().getFileName());
                    if (importSingleFile (sub, cat))
                        ++added;
                }
            }
            else if (f.existsAsFile() && f.hasFileExtension (".wav"))
            {
                const juce::String cat = forcedFolder.isNotEmpty()
                                             ? sanitizeFolder (forcedFolder)
                                             : "General";
                if (importSingleFile (f, cat))
                    ++added;
            }
        }

        if (added > 0)
        {
            sortItems();
            save();
        }
        return added;
    }

    bool deleteByPath (const juce::String& filePath)
    {
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (items[i].filePath == filePath)
            {
                juce::File f (items[i].filePath);
                if (f.existsAsFile() && f.isAChildOf (getLibraryDir()))
                    f.deleteFile();
                items.erase (items.begin() + static_cast<ptrdiff_t> (i));
                save();
                return true;
            }
        }
        return false;
    }

    juce::StringArray getFolders() const
    {
        juce::StringArray folders;
        for (const auto& it : items)
            if (it.folder.isNotEmpty() && ! folders.contains (it.folder))
                folders.add (it.folder);
        folders.sort (true);
        return folders;
    }

    std::vector<IrLibraryItem> getFiltered (const juce::String& folderFilter) const
    {
        std::vector<IrLibraryItem> out;
        for (const auto& it : items)
        {
            if (folderFilter.isNotEmpty() && it.folder != folderFilter)
                continue;
            out.push_back (it);
        }
        return out;
    }

    int getTotalCount() const noexcept { return static_cast<int> (items.size()); }

private:
    static juce::String sanitizeFolder (const juce::String& raw)
    {
        auto s = raw.trim();
        if (s.isEmpty()) return "General";
        s = s.replaceCharacters ("\\/:*?\"<>|", "_________");
        return s.substring (0, 64);
    }

    bool importSingleFile (const juce::File& src, const juce::String& folder)
    {
        if (! src.existsAsFile()) return false;

        juce::MemoryBlock mb;
        if (! src.loadFileAsData (mb) || mb.getSize() == 0)
            return false;

        const juce::String hash = juce::SHA256 (mb).toHexString();
        for (const auto& existing : items)
            if (existing.sha256 == hash)
                return false;

        const juce::String safeFolder = sanitizeFolder (folder);
        auto destDir = getLibraryDir().getChildFile (safeFolder);
        if (! destDir.exists())
            destDir.createDirectory();

        auto destFile = destDir.getChildFile (src.getFileName());
        if (destFile.existsAsFile())
            destFile = destDir.getNonexistentChildFile (src.getFileNameWithoutExtension(), ".wav", false);

        if (! destFile.replaceWithData (mb.getData(), mb.getSize()))
            return false;

        IrLibraryItem it;
        it.name     = src.getFileNameWithoutExtension();
        it.folder   = safeFolder;
        it.filePath = destFile.getFullPathName();
        it.sha256   = hash;
        items.push_back (it);
        return true;
    }

    void sortItems()
    {
        std::sort (items.begin(), items.end(), [] (const IrLibraryItem& a, const IrLibraryItem& b)
        {
            const int fc = a.folder.compareIgnoreCase (b.folder);
            if (fc != 0) return fc < 0;
            return a.name.compareIgnoreCase (b.name) < 0;
        });
    }

    std::vector<IrLibraryItem> items;
};

// =========================================================================
// Named Snapshots / Presets (%APPDATA%/NAMPlayer/snapshots.json)
// =========================================================================
struct SnapshotItem
{
    juce::String name;
    juce::String namPathL;
    juce::String namPathR;
    juce::String irPath;
    bool irEnabled = false;
    juce::String paramsXml;
};

class SnapshotStore
{
public:
    SnapshotStore()
    {
        load();
    }

    static juce::File getFile()
    {
        return NamLibrary::getRootDir().getChildFile ("snapshots.json");
    }

    void load()
    {
        items.clear();
        auto f = getFile();
        if (! f.existsAsFile())
            return;

        auto parsed = juce::JSON::parse (f.loadFileAsString());
        if (auto* arr = parsed.getArray())
        {
            for (const auto& v : *arr)
            {
                if (auto* obj = v.getDynamicObject())
                {
                    SnapshotItem s;
                    s.name      = obj->getProperty ("name").toString().trim();
                    s.namPathL  = obj->getProperty ("namPathL").toString();
                    s.namPathR  = obj->getProperty ("namPathR").toString();
                    s.irPath    = obj->getProperty ("irPath").toString();
                    s.irEnabled = static_cast<bool> (obj->getProperty ("irEnabled"));
                    s.paramsXml = obj->getProperty ("paramsXml").toString();
                    if (s.name.isNotEmpty())
                        items.push_back (s);
                }
            }
        }
        sortItems();
    }

    void save() const
    {
        juce::Array<juce::var> arr;
        for (const auto& s : items)
        {
            auto* obj = new juce::DynamicObject();
            obj->setProperty ("name",      s.name);
            obj->setProperty ("namPathL",  s.namPathL);
            obj->setProperty ("namPathR",  s.namPathR);
            obj->setProperty ("irPath",    s.irPath);
            obj->setProperty ("irEnabled", s.irEnabled);
            obj->setProperty ("paramsXml", s.paramsXml);
            arr.add (juce::var (obj));
        }
        getFile().replaceWithText (juce::JSON::toString (juce::var (arr), false));
    }

    void saveOrUpdate (const SnapshotItem& snap)
    {
        if (snap.name.trim().isEmpty()) return;
        for (auto& existing : items)
        {
            if (existing.name.equalsIgnoreCase (snap.name.trim()))
            {
                existing = snap;
                existing.name = snap.name.trim();
                sortItems();
                save();
                return;
            }
        }
        SnapshotItem copy = snap;
        copy.name = snap.name.trim();
        items.push_back (copy);
        sortItems();
        save();
    }

    bool removeByName (const juce::String& name)
    {
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (items[i].name.equalsIgnoreCase (name.trim()))
            {
                items.erase (items.begin() + static_cast<ptrdiff_t> (i));
                save();
                return true;
            }
        }
        return false;
    }

    const SnapshotItem* findByName (const juce::String& name) const
    {
        for (const auto& s : items)
            if (s.name.equalsIgnoreCase (name.trim()))
                return &s;
        return nullptr;
    }

    const std::vector<SnapshotItem>& getAll() const noexcept { return items; }

private:
    void sortItems()
    {
        std::sort (items.begin(), items.end(), [] (const SnapshotItem& a, const SnapshotItem& b)
        {
            return a.name.compareIgnoreCase (b.name) < 0;
        });
    }

    std::vector<SnapshotItem> items;
};
