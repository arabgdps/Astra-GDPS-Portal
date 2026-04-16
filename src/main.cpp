#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>

#include <filesystem>

using namespace geode::prelude;
namespace fs = std::filesystem;

// ServerAPI is provided by the Server API mod dependency.
namespace ServerAPI {
    void setServer(std::string const& baseUrl, std::string const& saveNamespace);
}

namespace {
    constexpr auto kAstraEnabledKey = "astra-mode-enabled";
    constexpr auto kAstraBaseUrl = "https://astragdps.ps.fhgdps.com/";
    constexpr auto kOfficialBaseUrl = "https://www.boomlings.com/database/";

    constexpr auto kMainSave = "CCGameManager.dat";
    constexpr auto kMainLevels = "CCLocalLevels.dat";
    constexpr auto kAstraSave = "astra_CCGameManager.dat";
    constexpr auto kAstraLevels = "astra_CCLocalLevels.dat";

    fs::path getSaveDirectory() {
        auto writablePath = CCFileUtils::sharedFileUtils()->getWritablePath();
        return fs::path(writablePath);
    }

    void ensureAstraSavesExist() {
        auto dir = getSaveDirectory();

        auto mainSave = dir / kMainSave;
        auto mainLevels = dir / kMainLevels;
        auto astraSave = dir / kAstraSave;
        auto astraLevels = dir / kAstraLevels;

        std::error_code ec;
        if (!fs::exists(astraSave) && fs::exists(mainSave)) {
            fs::copy_file(mainSave, astraSave, fs::copy_options::overwrite_existing, ec);
            if (ec) {
                log::warn("Failed to clone {} -> {} ({})", mainSave.string(), astraSave.string(), ec.message());
            }
        }

        ec.clear();
        if (!fs::exists(astraLevels) && fs::exists(mainLevels)) {
            fs::copy_file(mainLevels, astraLevels, fs::copy_options::overwrite_existing, ec);
            if (ec) {
                log::warn("Failed to clone {} -> {} ({})", mainLevels.string(), astraLevels.string(), ec.message());
            }
        }
    }

    void resetOnlineRotationState() {
        // Clear daily / weekly / event caches when switching server environments.
        auto glm = GameLevelManager::sharedState();
        if (!glm) {
            return;
        }

        glm->m_dailyID = 0;
        glm->m_weeklyID = 0;
        glm->m_eventID = 0;

        glm->m_dailyTimeLeft = 0;
        glm->m_weeklyTimeLeft = 0;
        glm->m_eventTimeLeft = 0;
    }

    void applyServerMode(bool astraEnabled) {
        if (astraEnabled) {
            ensureAstraSavesExist();
            ServerAPI::setServer(kAstraBaseUrl, "astra-save");
        } else {
            ServerAPI::setServer(kOfficialBaseUrl, "gd-save");
        }

        resetOnlineRotationState();
        Mod::get()->setSavedValue(kAstraEnabledKey, astraEnabled);
    }

    void restartGameSafely() {
        // Save data first so we don't lose progress before restart.
        auto gameManager = GameManager::sharedState();
        if (gameManager) {
            gameManager->save();
        }

        geode::utils::game::restart();
    }
}

class $modify(AstraPortalMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        auto menu = this->getChildByID("main-menu");
        if (!menu) {
            return true;
        }

        auto astraLabel = CCLabelBMFont::create("Astra", "bigFont.fnt");
        astraLabel->setScale(0.45f);

        auto buttonSprite = ButtonSprite::create(
            astraLabel,
            0x32,
            true,
            "goldFont.fnt",
            "GJ_button_01.png",
            30.0f,
            0.8f
        );

        bool astraEnabled = Mod::get()->getSavedValue<bool>(kAstraEnabledKey);
        buttonSprite->setColor(astraEnabled ? ccc3(90, 255, 120) : ccc3(255, 255, 255));

        auto button = CCMenuItemSpriteExtra::create(buttonSprite, this, menu_selector(AstraPortalMenuLayer::onAstraToggle));
        button->setID("astra-toggle-button");

        menu->addChild(button);
        menu->updateLayout();
        return true;
    }

    void onAstraToggle(CCObject*) {
        bool wasEnabled = Mod::get()->getSavedValue<bool>(kAstraEnabledKey);
        bool nextEnabled = !wasEnabled;

        auto title = "Switch Server";
        auto message = nextEnabled
            ? "Enable Astra mode? The game will restart to apply Astra server + isolated saves."
            : "Disable Astra mode? The game will restart and return to official servers.";

        createQuickPopup(
            title,
            message,
            "Cancel",
            "OK",
            [nextEnabled](auto, bool accepted) {
                if (!accepted) {
                    return;
                }

                applyServerMode(nextEnabled);
                restartGameSafely();
            }
        );
    }
};
