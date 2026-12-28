#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <vector>

struct NamLibraryItem
{
    juce::String name;      // Display name (filename without .nam)
    juce::String folder;    // Category / subfolder name (e.g. "Petrucci", "General")
    juce::String filePath;  // Full path inside %APPDATA%/NAMPlayer/Library/...
    juce::String sha256;    // Deduplication hash
    bool favorite = false;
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
       #if JUCE_WINDOWS
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("NAMPlayer");
       #else
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("NAMPlayer");
       #endif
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
                    it.name     = obj->getProperty ("name").toString();
                    it.folder   = obj->getProperty ("folder").toString();
                    it.filePath = obj->getProperty ("filePath").toString();
                    it.sha256   = obj->getProperty ("sha256").toString();
                    it.favorite = static_cast<bool> (obj->getProperty ("favorite"));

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
            obj->setProperty ("favorite", it.favorite);
            arr.add (juce::var (obj));
        }
        getIndexFile().replaceWithText (juce::JSON::toString (juce::var (arr), false));
    }

    // Returns number of newly imported files (skips duplicates by SHA-256)
    int importPaths (const juce::StringArray& paths, const juce::String& forcedFolder = {})
    {
        int added = 0;
        for (const auto& p : paths)
        {
            juce::File f (p);
            if (f.isDirectory())
            {
                const juce::String folderName = forcedFolder.isNotEmpty() ? forcedFolder : sanitizeFolder (f.getFileName());
                juce::Array<juce::File> found;
                f.findChildFiles (found, juce::File::findFiles, true, "*.nam");
                for (const auto& sub : found)
                {
                    juce::String cat = folderName;
                    // If nested subfolder exists inside dropped folder, use immediate parent folder name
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

    // folderFilter: "" = All, "__FAV__" = Favorites, otherwise exact folder name
    std::vector<NamLibraryItem> getFiltered (const juce::String& folderFilter,
                                             const juce::String& searchText) const
    {
        std::vector<NamLibraryItem> out;
        const juce::String q = searchText.trim().toLowerCase();

        for (const auto& it : items)
        {
            if (folderFilter == "__FAV__" && ! it.favorite)
                continue;
            if (folderFilter.isNotEmpty() && folderFilter != "__FAV__" && it.folder != folderFilter)
                continue;
            if (q.isNotEmpty() && ! it.name.toLowerCase().contains (q) && ! it.folder.toLowerCase().contains (q))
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
                return false; // Duplicate skipped

        auto destDir = getLibraryDir().getChildFile (sanitizeFolder (folder));
        if (! destDir.exists())
            destDir.createDirectory();

        auto destFile = destDir.getChildFile (src.getFileName());
        if (destFile.existsAsFile())
            destFile = destDir.getNonexistentChildFile (src.getFileNameWithoutExtension(), ".nam", false);

        if (! destFile.replaceWithData (mb.getData(), mb.getSize()))
            return false;

        NamLibraryItem it;
        it.name     = src.getFileNameWithoutExtension();
        it.folder   = sanitizeFolder (folder);
        it.filePath = destFile.getFullPathName();
        it.sha256   = hash;
        it.favorite = false;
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
