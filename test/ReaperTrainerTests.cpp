#include "ReaperTrainer/TrainerConfig.h"

#include <Windows.h>
#include <objbase.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

struct HandleCloser
{
    void operator()(HANDLE handle) const noexcept
    {
        CloseHandle(handle);
    }
};

using UniqueHandle = std::unique_ptr<void, HandleCloser>;

class CleanupFixture
{
    public:
    explicit CleanupFixture(const std::filesystem::path& path)
        : path_(path)
    {
    }

    ~CleanupFixture()
    {
        std::error_code error;
        std::filesystem::remove_all(path_, error);

        if (error)
        {
            std::cerr << "Could not remove build cleanup fixture: " << error.message() << '\n';
        }
    }

    private:
    std::filesystem::path path_;
};

class BuildCleanupTest
{
    public:
    static void run(
        const std::filesystem::path& msbuildPath,
        const std::filesystem::path& project,
        std::wstring_view configuration);

    protected:
    static UniqueHandle lockFile(const std::filesystem::path& path, DWORD access, DWORD sharing);
    static void runBuildCleanup(
        const std::filesystem::path& msbuildPath,
        const std::filesystem::path& projectPath,
        const std::filesystem::path& intermediateDirectory,
        const std::filesystem::path& outputDirectory,
        std::wstring_view configuration);
    static void writeFixtureFile(const std::filesystem::path& path, std::string_view fixtureContent);
};

void BuildCleanupTest::run(
    const std::filesystem::path& msbuildPath,
    const std::filesystem::path& project,
    std::wstring_view configuration)
{
    if (configuration != L"Debug" && configuration != L"Release")
    {
        throw std::invalid_argument("Build cleanup tests require Debug or Release configuration.");
    }

    GUID guid{};
    std::array<wchar_t, 39> fixtureId{};

    if (FAILED(CoCreateGuid(&guid)) ||
        StringFromGUID2(guid, fixtureId.data(), static_cast<int>(fixtureId.size())) == 0)
    {
        throw std::runtime_error("Could not create a unique build cleanup fixture.");
    }

    const std::filesystem::path projectPath = std::filesystem::absolute(project);
    const std::filesystem::path fixturePath =
        projectPath.parent_path() / L"Testing\\BuildCleanup" / fixtureId.data();
    const CleanupFixture fixture(fixturePath);
    const std::filesystem::path intermediateDirectory = fixturePath / L"intermediate";
    const std::filesystem::path outputDirectory = fixturePath / L"output";
    const std::filesystem::path generatedDirectory = intermediateDirectory / L"GeneratedFiles";
    const std::filesystem::path logPath = intermediateDirectory / L"ReaperTrainer.log";
    const std::array<std::filesystem::path, 3> projectionHeaders{
        generatedDirectory / L"winrt\\Windows.UI.Xaml.Controls.h",
        generatedDirectory / L"winrt\\impl\\Microsoft.UI.Xaml.Controls.1.h",
        generatedDirectory / L"winrt\\base.h"
    };
    const std::wstring projectFileName = projectPath.filename().wstring();
    const std::array<std::filesystem::path, 12> generatedFiles{
        generatedDirectory / L"cleanup-sentinel.g.h",
        generatedDirectory / L"module.g.cpp",
        generatedDirectory / L"winrt\\ReaperTrainer.h",
        generatedDirectory / L"winrt\\ReaperTrainer.Nested.h",
        generatedDirectory / L"winrt\\impl\\ReaperTrainer.0.h",
        generatedDirectory / L"winrt\\impl\\ReaperTrainer.Nested.1.h",
        intermediateDirectory / L"Merged\\cleanup-sentinel.winmd",
        intermediateDirectory / L"Unmerged\\cleanup-sentinel.winmd",
        outputDirectory / L"ReaperTrainer.winmd",
        intermediateDirectory / (projectFileName + L".cppwinrt_plat.rsp"),
        intermediateDirectory / (projectFileName + L".cppwinrt_ref.rsp"),
        intermediateDirectory / (projectFileName + L".cppwinrt_comp.rsp")
    };
    const std::array<std::filesystem::path, 8> preservedFiles{
        logPath,
        intermediateDirectory / L"cleanup-sentinel.obj",
        intermediateDirectory / L"cleanup-sentinel.lib",
        intermediateDirectory / L"ReaperTrainer.tlog\\CL.write.1.tlog",
        generatedDirectory / L"winrt\\coroutine.h",
        projectionHeaders[0], projectionHeaders[1], projectionHeaders[2]
    };
    constexpr std::string_view fixtureContent = "Build cleanup regression fixture.";

    for (const std::filesystem::path& path : generatedFiles)
    {
        writeFixtureFile(path, fixtureContent);
    }

    for (const std::filesystem::path& path : preservedFiles)
    {
        writeFixtureFile(path, fixtureContent);
    }

    {
        // Match VS log and IntelliSense handles: neither allows deletion.
        std::vector<UniqueHandle> lockedFiles;
        lockedFiles.push_back(lockFile(
            logPath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE));

        for (const std::filesystem::path& path : projectionHeaders)
        {
            lockedFiles.push_back(lockFile(path, GENERIC_READ, FILE_SHARE_READ));
        }

        runBuildCleanup(
            std::filesystem::absolute(msbuildPath), projectPath,
            intermediateDirectory, outputDirectory, configuration);
    }

    for (const std::filesystem::path& path : generatedFiles)
    {
        if (std::filesystem::exists(path))
        {
            throw std::runtime_error("Cleanup did not delete generated file: " + path.string());
        }
    }

    for (const std::filesystem::path& path : preservedFiles)
    {
        std::ifstream file;
        file.exceptions(std::ios::failbit | std::ios::badbit);
        file.open(path, std::ios::binary);
        const std::string content{std::istreambuf_iterator<char>(file), {}};

        if (content != fixtureContent)
        {
            throw std::runtime_error("Cleanup changed an unrelated build artifact: " + path.string());
        }
    }

    std::filesystem::remove_all(fixturePath);
}

UniqueHandle BuildCleanupTest::lockFile(const std::filesystem::path& path, DWORD access, DWORD sharing)
{
    const HANDLE handle = CreateFileW(
        path.c_str(), access, sharing, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (handle == INVALID_HANDLE_VALUE)
    {
        throw std::system_error(
            static_cast<int>(GetLastError()), std::system_category(), "Could not lock fixture file");
    }

    return UniqueHandle(handle);
}

void BuildCleanupTest::runBuildCleanup(
    const std::filesystem::path& msbuildPath,
    const std::filesystem::path& projectPath,
    const std::filesystem::path& intermediateDirectory,
    const std::filesystem::path& outputDirectory,
    std::wstring_view configuration)
{
    std::wstring command =
        L"\"" + msbuildPath.wstring() + L"\" \"" + projectPath.wstring() +
        L"\" /nologo /verbosity:quiet /target:CppWinRTClean /p:IntDir=\"" +
        intermediateDirectory.wstring() + L"\\\\\" /p:OutDir=\"" +
        outputDirectory.wstring() + L"\\\\\" /p:Configuration=" +
        std::wstring(configuration) + L" /p:Platform=x64";

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION processInfo{};

    if (!CreateProcessW(
            msbuildPath.c_str(), command.data(), nullptr, nullptr, TRUE, 0, nullptr,
            projectPath.parent_path().c_str(), &startup, &processInfo))
    {
        throw std::system_error(
            static_cast<int>(GetLastError()), std::system_category(), "Could not start MSBuild");
    }

    const UniqueHandle process(processInfo.hProcess);
    const UniqueHandle thread(processInfo.hThread);

    if (WaitForSingleObject(process.get(), INFINITE) != WAIT_OBJECT_0)
    {
        throw std::system_error(
            static_cast<int>(GetLastError()), std::system_category(), "Could not wait for MSBuild");
    }

    DWORD exitCode{};

    if (!GetExitCodeProcess(process.get(), &exitCode))
    {
        throw std::system_error(
            static_cast<int>(GetLastError()), std::system_category(), "Could not read MSBuild exit code");
    }

    if (exitCode != 0)
    {
        throw std::runtime_error(
            "C++/WinRT cleanup failed with locked build files (exit code " +
            std::to_string(exitCode) + ").");
    }
}

void BuildCleanupTest::writeFixtureFile(const std::filesystem::path& path, std::string_view fixtureContent)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(path, std::ios::binary);
    file << fixtureContent;
    file.close();
}

int wmain(int argc, wchar_t** argv)
{
    const bool cleanupMode = argc > 1 && std::wstring_view(argv[1]) == L"--build-cleanup";

    if ((!cleanupMode && argc != 2) || (cleanupMode && argc != 5))
    {
        std::cerr << "Expected a trainer.yaml path, or --build-cleanup <MSBuild> <project> <Debug|Release>.\n";
        return 2;
    }

    try
    {
        if (cleanupMode)
        {
            BuildCleanupTest::run(argv[2], argv[3], argv[4]);
            std::cout << "All ReaperTrainer build cleanup checks passed.\n";
            return 0;
        }

        const TrainerConfig config = TrainerConfig::load(std::filesystem::path(argv[1]));

        if (config.defaultLanguage() != "zh-CN" ||
            config.defaultMoneyAmount() != 10000 ||
            config.defaultMoneyAddAmount() != 100 ||
            config.defaultSkillChoices() != 1 ||
            config.maximumSkillChoices() != 99 ||
            config.processScanIntervalMilliseconds() != 1000 ||
            config.autoCollectIntervalMilliseconds() != 50 ||
            config.autoCollectStepPixels() != 30 ||
            config.autoCollectRecoveryMilliseconds() != 5000 ||
            !config.autoCollectEnabledByDefault() ||
            config.gameModuleSize() != 0x228000ULL ||
            config.languages().size() != 2)
        {
            throw std::runtime_error("YAML configuration values do not match the expected defaults.");
        }

        if (config.text("zh-CN", "app.title") == config.text("en", "app.title"))
        {
            throw std::runtime_error("Localized titles should differ.");
        }

        if (config.text("zh-CN", "ui.money_title") != "金币修改" ||
            config.text("en", "ui.money_title") != "Gold editor" ||
        config.text("zh-CN", "ui.waiting_for_player").find("{0}") == std::string::npos ||
        config.text("en", "ui.player_detected").empty() ||
            config.text("zh-CN", "ui.current_money_value").find("{0}") == std::string::npos ||
            config.text("en", "ui.current_money_value").find("{0}") == std::string::npos ||
            config.text("zh-CN", "ui.progress_data_not_ready").empty() ||
            config.text("en", "ui.progress_data_not_ready").empty() ||
            config.text("zh-CN", "ui.money_data_not_ready").empty() ||
            config.text("en", "ui.money_data_invalid").empty() ||
            config.text("zh-CN", "ui.money_updated").empty() ||
            config.text("en", "ui.money_added").empty() ||
            config.text("zh-CN", "ui.money_save_note").empty() ||
            config.text("en", "ui.money_save_note").empty() ||
            config.text("zh-CN", "ui.skill_learned_placeholder").empty() ||
            config.text("en", "ui.skill_learned_placeholder").empty() ||
            config.text("zh-CN", "ui.coin_drop_candidates").find("{0}") == std::string::npos ||
            config.text("en", "ui.spark_entity_candidates").find("{0}") == std::string::npos ||
            config.text("zh-CN", "ui.auto_collect_running").find("{4}") == std::string::npos ||
            config.text("en", "ui.auto_collect_running").find("{4}") == std::string::npos ||
            config.text("zh-CN", "ui.auto_collect_help").find("{1}") == std::string::npos ||
            config.text("en", "ui.auto_collect_help").find("{0}") == std::string::npos ||
            config.text("zh-CN", "ui.auto_collect_help").find("{2}") == std::string::npos ||
            config.text("en", "ui.auto_collect_help").find("{2}") == std::string::npos ||
            config.text("zh-CN", "ui.auto_collect_unavailable").empty() ||
            config.text("zh-CN", "ui.auto_collect_waiting").empty() ||
            config.text("en", "ui.auto_collect_waiting").empty() ||
            config.text("en", "ui.auto_collect_restored").empty())
        {
            throw std::runtime_error("Localized trainer text is missing or malformed.");
        }

        constexpr std::array<int, 30> gameSkillIds{
            1325, 1326, 1347, 1348, 1328, 1334, 1335, 1340, 1351, 1341,
            1331, 1332, 1343, 1329, 1352, 1342, 1344, 1350, 1353, 1339,
            1349, 1330, 1336, 1337, 1327, 1354, 1333, 1346, 1338, 1345
        };

        for (const int skillId : gameSkillIds)
        {
            if (config.skillName("zh-CN", skillId).empty() ||
                config.skillName("en", skillId).empty())
            {
                throw std::runtime_error("A supported skill is missing its configured name.");
            }
        }

        if (config.skillName("zh-CN", 1331) != "Mighty Slam" ||
            config.skillName("en", 1352) != "Concussion" ||
            !config.skillName("en", 0).empty())
        {
            throw std::runtime_error("Skill name lookup returned an unexpected result.");
        }

        std::cout << "All ReaperTrainer module checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
