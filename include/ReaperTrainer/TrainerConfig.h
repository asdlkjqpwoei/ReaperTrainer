#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

class TrainerConfig
{
    public:
    // Accessors
    inline bool autoCollectEnabledByDefault() const noexcept { return autoCollectEnabledByDefault_; }

    inline int autoCollectIntervalMilliseconds() const noexcept { return autoCollectIntervalMilliseconds_; }

    inline int autoCollectRecoveryMilliseconds() const noexcept { return autoCollectRecoveryMilliseconds_; }

    inline int autoCollectStepPixels() const noexcept { return autoCollectStepPixels_; }

    inline const std::string& defaultLanguage() const noexcept { return defaultLanguage_; }

    inline int defaultMoneyAddAmount() const noexcept { return defaultMoneyAddAmount_; }

    inline int defaultMoneyAmount() const noexcept { return defaultMoneyAmount_; }

    inline int defaultSkillChoices() const noexcept { return defaultSkillChoices_; }

    inline unsigned long long gameModuleSize() const noexcept { return gameModuleSize_; }

    inline const std::string& gamePackageFamily() const noexcept { return gamePackageFamily_; }

    inline const std::string& gameSha256() const noexcept { return gameSha256_; }

    inline const std::vector<std::string>& languages() const noexcept { return languageCodes_; }

    inline int maximumSkillChoices() const noexcept { return maximumSkillChoices_; }

    inline int processScanIntervalMilliseconds() const noexcept { return processScanIntervalMilliseconds_; }

    // Loading
    static TrainerConfig load(const std::filesystem::path& path);

    // Localization
    std::string skillName(const std::string& language, int skillId) const;
    const std::string& text(const std::string& language, const std::string& key) const;

    private:
    using LocalizedStrings = std::unordered_map<std::string, std::string>;
    using LanguageStrings = std::unordered_map<std::string, LocalizedStrings>;

    std::string defaultLanguage_;
    std::string gamePackageFamily_;
    std::string gameSha256_;
    int defaultMoneyAmount_{};
    int defaultMoneyAddAmount_{};
    int defaultSkillChoices_{};
    int maximumSkillChoices_{};
    int processScanIntervalMilliseconds_{};
    int autoCollectIntervalMilliseconds_{};
    int autoCollectStepPixels_{};
    int autoCollectRecoveryMilliseconds_{};
    bool autoCollectEnabledByDefault_{};
    unsigned long long gameModuleSize_{};
    std::vector<std::string> languageCodes_;
    LanguageStrings languages_;
};
