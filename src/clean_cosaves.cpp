#include "clean_cosaves.h"

namespace Util::CoSaves
{
    // path::string() throws on characters outside the ANSI code page
    static std::string ToUTF8(const std::filesystem::path& a_path)
    {
        const auto u8 = a_path.u8string();
        return { reinterpret_cast<const char*>(u8.data()), u8.size() };
    }

    std::optional<std::filesystem::path> GetSavesPath()
    {
        wchar_t*                                                       buffer;
        auto                                                           result = REX::W32::SHGetKnownFolderPath(REX::W32::FOLDERID_Documents, KNOWN_FOLDER_FLAG::KF_FLAG_DEFAULT, nullptr, std::addressof(buffer));
        std::unique_ptr<wchar_t[], decltype(&REX::W32::CoTaskMemFree)> mydocs(buffer, REX::W32::CoTaskMemFree);
        if (result != S_OK)
            return std::nullopt;

        std::filesystem::path path = mydocs.get();
        path /= "My Games"sv;
        path /= "Skyrim Special Edition"sv;

        auto sLocalSavePath = RE::GetINISetting("sLocalSavePath:General");
        if (sLocalSavePath)
            path /= sLocalSavePath->GetString();
        else {
            REX::ERROR("Failed to get local save path ini setting"sv);
            return std::nullopt;
        }

        std::error_code ec;
        if (!std::filesystem::exists(path, ec) || ec) {
            REX::ERROR("Path \"{}\" does not exist"sv, ToUTF8(path));
            if (ec)
                REX::ERROR("Error message: {}"sv, ec.message());

            return std::nullopt;
        } else
            return std::make_optional(std::move(path));
    }

    bool Clean()
    {
        auto savesPath = GetSavesPath();
        if (!savesPath)
            return false;

        REX::TRACE("cleaning cosaves in path {}"sv, ToUTF8(*savesPath));

        std::vector<std::filesystem::path> matches;
        std::error_code                    ec;

        // non-throwing overloads + wide-string compare: save names with non-ANSI characters made filename().string() throw and crash on startup
        std::error_code iterEc;
        for (std::filesystem::directory_iterator it(*savesPath, iterEc), end; !iterEc && it != end; it.increment(iterEc)) {
            if (it->is_regular_file(ec)) {
                const auto& cosave = it->path();
                if (_wcsicmp(cosave.extension().c_str(), L".skse") == 0) {
                    auto save = cosave;
                    save.replace_extension(".ess"sv);
                    if (!std::filesystem::exists(save, ec)) {
                        if (!ec)
                            matches.push_back(cosave);
                        else
                            REX::ERROR("Error while checking if \"{}\" exists: {}"sv, ToUTF8(save), ec.message());
                    }
                }
            }
        }

        for (const auto& match : matches) {
            REX::TRACE("removing \"{}\""sv, ToUTF8(match));
            if (!std::filesystem::remove(match, ec) || ec) {
                REX::ERROR("Failed to remove \"{}\""sv, ToUTF8(match));
                if (ec)
                    REX::ERROR("Error message: {}"sv, ec.message());
            }
        }

        return true;
    }
}