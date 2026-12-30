#pragma once
#ifdef FEATURE_SYNTH
#include "Platform.h"
#include "PolySynth/FileSystem.h"

class FileSystemAdapter : public polysynth::FileSystem
{
  public:
    FileSystemAdapter(std::string (*pathPrefix)(::FileSystem*), ::FileSystem* platformFileSystem);

    std::vector<std::string_view> listFiles(const std::string& path,
                                            std::function<bool(const ::std::string& name)> matcher,
                                            tiny_optional<int> maxFiles) override;

    std::optional<polysynth::FileSystem::FileHandle> open(
      const std::string& path,
      polysynth::FileSystem::OpenOptions options) override;
    void close(FileHandle file) override;
    bool write(FileHandle file, std::span<const uint8_t> data) override;
    int32_t read(FileHandle file, std::span<uint8_t> buf) override;
    bool seek(FileHandle file, int offset) override;

    void createFolder(const std::string& path) override;

    static void staticInit();
    // Twisted (CE-009): a plugin preset holds the number of the part it was saved in (200 to 202). While it is read, that
    // number becomes this part's. -1: off
    static void setPluginPart(int part);

  private:
    ::FileSystem* platformFileSystem;
    std::string (*pathPrefix)(::FileSystem*); // Twisted: asked every time, the folder can change (CE-023)

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
    static char* fileNamesBuffer;
    static char** listDataName;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    int fileCount;
};
#endif
