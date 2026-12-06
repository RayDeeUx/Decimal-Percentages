#include <cvolton.level-id-api/EditorIDs.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/modify/LevelPage.hpp>
#include <ctre.hpp>

#define MARIOMASTR "mariomastr.progress_of_editor_levels"
#define DEATHSCREENTWEAKS "raydeeux.deathscreentweaks"
#define BLITZKRIEG "zhulis.blitzkrieg"
#define EZKIDTRIX_TOMFOOLERY "ezkidtrix.best-in.percent"

// see https://regex101.com/r/zSjPYV/1
// this also works against some fuckassery ezkidtrix did in their mod
#define FUCKASS_PERCENTAGE_REGEX R"(^(?:(?:\d+(?:\.\d+)?%?))([^\n\d.%,]+)(\d+(?:\.\d+)?%)$)"

// see https://regex101.com/r/woX7qS/1
#define PERCENTAGE_REGEX R"(^(?:(?:\d+(?:\.\d+)?%?))([^\n\d]*)+(\d+(?:\.\d+)?%)$)"

#define TRAILING_ZEROES_REGEX R"((.*[^0])(0+)$)"
#define ALL_ZEROES_REGEX R"(^0\.0+%$)"

auto percentageRegex(const std::string_view sample) {
	return ctre::search<PERCENTAGE_REGEX, ctre::case_insensitive>(sample);
}

auto fuckassPercentageRegex(const std::string_view sample) {
	return ctre::search<FUCKASS_PERCENTAGE_REGEX, ctre::case_insensitive>(sample);
}

auto trailingZeroesRegex(const std::string_view sample) {
	return ctre::search<TRAILING_ZEROES_REGEX, ctre::case_insensitive>(sample);
}

auto allZeroesRegex(const std::string_view sample) {
	return ctre::search<ALL_ZEROES_REGEX, ctre::case_insensitive>(sample);
}

using namespace geode::prelude;

geode::Mod* dst = nullptr; // deathscreentweaks
bool calledAlready = false;
bool marioMastrMod = false;
bool ezkidtrixTmfly = false;
bool bitzkriegLoaded = false;

bool getBool(const std::string_view& key) {
	return Mod::get()->getSettingValue<bool>(key);
}

int64_t getDecimalPlaces(const bool qualifiedForInsaneMode = true) {
	auto decimalPlaces = Mod::get()->getSettingValue<int64_t>("decimalPlaces");
	if (!qualifiedForInsaneMode && decimalPlaces > 3 && !getBool("insaneMode")) decimalPlaces = 3;
	return decimalPlaces;
}

float getPercentageForLevel(GJGameLevel* level, const bool practice = false) {
	if (level->m_normalPercent.value() > 99 && !practice || level->m_practicePercent > 99 && practice) return 100.f;
	std::string str;
	if (level->m_levelType == GJLevelType::Editor) {
		str = fmt::format("percentage_{}_local_{}", practice ? "practice" : "normal", EditorIDs::getID(level));
	} else if (level->m_gauntletLevel) {
		str = fmt::format("percentage_{}_gauntlet_{}", practice ? "practice" : "normal", level->m_levelID.value());
	} else if (level->m_dailyID.value() == 0) {
		str = fmt::format("percentage_{}_{}", practice ? "practice" : "normal", level->m_levelID.value());
	} else {
		str = fmt::format("percentage_{}_{}_periodic_{}", practice ? "practice" : "normal", level->m_levelID.value(), level->m_dailyID.value());
	}
	if (!Mod::get()->hasSavedValue(str)) {
		Mod::get()->setSavedValue<float>(str, practice ? static_cast<float>(level->m_practicePercent) : static_cast<float>(level->m_normalPercent.value()));
	}
	return Mod::get()->getSavedValue<float>(str, practice ? static_cast<float>(level->m_practicePercent) : static_cast<float>(level->m_normalPercent.value()));
}

std::string roundPercentage(const float percentage, const bool qualifiedForInsaneMode = true) {
	if (percentage >= 100.f && getBool("ignoreHundredPercent")) return "100";
	auto roundedPercent = numToString<float>(percentage, getDecimalPlaces(qualifiedForInsaneMode));
	if (!getBool("noTrailingZeros")) return roundedPercent;
	if (roundedPercent.find('.') == std::string::npos) return roundedPercent; // if percentage (after accuracy is applied) does not have a decimal point, abort!
	auto match = trailingZeroesRegex(roundedPercent);
	if (!match || match.size() < 1 || match.size() > 3 || match.get<1>().to_string().empty() || match.get<2>().to_string().empty()) return roundedPercent;
	roundedPercent = match.get<1>().to_string();
	if (roundedPercent.ends_with('.')) roundedPercent.pop_back(); // if, after removing trailing zeroes, string ends with decimal point separtor, remove decimal point separator
	return roundedPercent;
}

std::string decimalPercentAsString(GJGameLevel *level, const bool practice = false, const bool qualifiedForInsaneMode = true) {
	return fmt::format("{}%", roundPercentage(getPercentageForLevel(level, practice), qualifiedForInsaneMode));
}

CCLabelBMFont* getLabelByID(CCNode* parent, const std::string& nodeID) {
	const auto node = typeinfo_cast<CCLabelBMFont*>(parent->getChildByIDRecursive(nodeID));
	if (!node) return nullptr;
	return node;
}

void savePercent(GJGameLevel* level, const float percent, const bool practice) {
	if (level->isPlatformer()) return;
	std::string str;
	if (level->m_levelType == GJLevelType::Editor) {
		str = fmt::format("percentage_{}_local_{}", practice ? "practice" : "normal", EditorIDs::getID(level));
	} else if (level->m_gauntletLevel) {
		str = fmt::format("percentage_{}_gauntlet_{}", practice ? "practice" : "normal", level->m_levelID.value());
	} else if (level->m_dailyID.value() == 0) {
		str = fmt::format("percentage_{}_{}", practice ? "practice" : "normal", level->m_levelID.value());
	} else {
		str = fmt::format("percentage_{}_{}_periodic_{}", practice ? "practice" : "normal", level->m_levelID.value(), level->m_dailyID.value());
	}
	Mod::get()->setSavedValue<float>(str, percent);
}

$on_game(ModsLoaded) {
	if (Loader::get()->isModLoaded(MARIOMASTR)) marioMastrMod = true;
	if (Loader::get()->isModLoaded(BLITZKRIEG)) bitzkriegLoaded = true;
	if (Loader::get()->isModLoaded(EZKIDTRIX_TOMFOOLERY)) ezkidtrixTmfly = true;
	dst = Loader::get()->getLoadedMod(DEATHSCREENTWEAKS);
}

class $modify(MyGJGameLevel, GJGameLevel) {
	static void onModify(auto& self) {
		(void) self.setHookPriority("GJGameLevel::savePercentage", -3999);
	}
	void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
		GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
		if (this->isPlatformer()) return;
		const auto pl = PlayLayer::get();
		if (getBool("logging")) log::info("=== level ID vs daily/weekly/event ID debug info ===\ndaily/weekly ID: {}\nlevel ID: {}\nis gauntlet:", m_dailyID.value(), m_levelID.value(), m_gauntletLevel);
		if (!pl) return savePercent(this, static_cast<float>(percent), isPracticeMode);
		if (pl->getCurrentPercent() > getPercentageForLevel(this, isPracticeMode)) return savePercent(this, PlayLayer::get()->getCurrentPercent(), isPracticeMode);
	}
};

class $modify(MyLevelInfoLayer, LevelInfoLayer) {
	static void onModify(auto& self) {
		(void) self.setHookPriority("LevelInfoLayer::init", -3999);
	}
	bool init(GJGameLevel* level, bool challenge) {
		if (!LevelInfoLayer::init(level, challenge)) return false;
		if (!getBool("enabled") || level->isPlatformer()) return true;
		if (CCLabelBMFont* normal = getLabelByID(this, "normal-mode-percentage")) {
			const std::string& dpAsString = decimalPercentAsString(level, false, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			auto dpAsFloat = utils::numFromString<float>(dpNoPercent);
			if (dpAsFloat.isErr()) return true;
			if (static_cast<int64_t>(dpAsFloat.unwrapOr(0.f)) != level->m_normalPercent.value()) return true;
			normal->setString(dpAsString.c_str());
		}
		if (CCLabelBMFont* practice = getLabelByID(this, "practice-mode-percentage")) {
			if (CCLabelBMFont* blitzkriegCompat = typeinfo_cast<CCLabelBMFont*>(this->getChildByID("practice-mode-label")); bitzkriegLoaded && blitzkriegCompat && static_cast<std::string>(blitzkriegCompat->getString()) != "Practice Mode") {
				return true;
			}
			const std::string& dpAsString = decimalPercentAsString(level, true, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			auto dpAsFloat = utils::numFromString<float>(dpNoPercent);
			if (dpAsFloat.isErr()) return true;
			if (static_cast<int64_t>(dpAsFloat.unwrapOr(0.f)) != level->m_practicePercent) return true;
			practice->setString(dpAsString.c_str());
		}
		return true;
	}
};

class $modify(MyPauseLayer, PauseLayer) {
	static void onModify(auto& self) {
		(void) self.setHookPriority("PauseLayer::customSetup", -3999);
	}
	virtual void customSetup() {
		PauseLayer::customSetup();
		if (!getBool("enabled")) return;
		auto pl = PlayLayer::get();
		if (!pl) return;
		auto level = pl->m_level;
		if (!level || level->isPlatformer()) return;
		if (CCLabelBMFont* normal = getLabelByID(this->m_mainLayer, "normal-progress-label")) {
			if (std::string(normal->getString()).starts_with("100") && getBool("ignoreHundredPercent")) return;
			std::string dpAsString = decimalPercentAsString(level, false, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			auto dpAsFloat = utils::numFromString<float>(dpNoPercent);
			if (dpAsFloat.isErr()) return;
			if (static_cast<int64_t>(dpAsFloat.unwrapOr(0.f)) != level->m_normalPercent.value()) return;
			normal->setString(dpAsString.c_str());
		}
		if (CCLabelBMFont* practice = getLabelByID(this->m_mainLayer, "practice-progress-label")) {
			if (CCLabelBMFont* blitzkriegCompat = typeinfo_cast<CCLabelBMFont*>(this->getChildByIDRecursive("practice-mode-label")); bitzkriegLoaded && blitzkriegCompat && static_cast<std::string>(blitzkriegCompat->getString()) != "Practice Mode") {
				return;
			}
			if (std::string(practice->getString()).starts_with("100") && getBool("ignoreHundredPercent")) return;
			std::string dpAsString = decimalPercentAsString(level, true, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			auto dpAsFloat = utils::numFromString<float>(dpNoPercent);
			if (dpAsFloat.isErr()) return;
			if (static_cast<int64_t>(dpAsFloat.unwrapOr(0.f)) != level->m_practicePercent) return;
			practice->setString(dpAsString.c_str());
		}
		if (CCLabelBMFont* cringeFest = getLabelByID(this->m_mainLayer, "best-label")) {
			if (CCLabelBMFont* blitzkriegCompat = typeinfo_cast<CCLabelBMFont*>(this->getChildByIDRecursive("mode-label")); bitzkriegLoaded && blitzkriegCompat && static_cast<std::string>(blitzkriegCompat->getString()) != "Practice Mode") {
				return;
			}
			std::string dpAsString = decimalPercentAsString(level, pl->m_isPracticeMode, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			auto dpAsFloat = utils::numFromString<float>(dpNoPercent);
			if (dpAsFloat.isErr()) return;
			if (static_cast<int64_t>(dpAsFloat.unwrapOr(0.f)) != (pl->m_isPracticeMode ? level->m_practicePercent : level->m_normalPercent.value())) return;
			cringeFest->setString((fmt::format("Best: {}", dpAsString)).c_str());
		}
		if (CCLabelBMFont* cringeFest = getLabelByID(this->m_mainLayer, "progress-label")) {
			if (CCLabelBMFont* blitzkriegCompat = typeinfo_cast<CCLabelBMFont*>(this->getChildByIDRecursive("mode-label")); bitzkriegLoaded && blitzkriegCompat && static_cast<std::string>(blitzkriegCompat->getString()) != "Practice Mode") {
				return;
			}
			cringeFest->setString(fmt::format("{}%", pl->getCurrentPercent()).c_str());
		}
	}
};

class $modify(MyLevelCell, LevelCell) {
	static void onModify(auto& self) {
		(void) self.setHookPriority("LevelCell::loadFromLevel", -3999);
	}
	void applyDecimalPercentage(GJGameLevel *level) {
		if (!level || level->isPlatformer()) return;
		CCLabelBMFont* percent = getLabelByID(this, "percentage-label");
		if (!percent) return;
		const std::string& dpAsString = decimalPercentAsString(level, false, false);
		if (dpAsString == "0%" || (utils::string::startsWith(dpAsString, "0.") && trailingZeroesRegex(dpAsString) && getBool("noTrailingZeros"))) return;
		std::string dpNoPercent = dpAsString;
		dpNoPercent.pop_back();
		const float dpAsFloat = utils::numFromString<float>(dpNoPercent).unwrapOr(-1.f);
		if (dpAsFloat <= 0.f) return;
		if (static_cast<int64_t>(dpAsFloat) != level->m_normalPercent.value()) {
			auto percentString = static_cast<std::string>(percent->getString());
			if (!percentString.ends_with('%') && percentString.length() < 2) return;
			percentString.pop_back();
			if (percentString.empty()) return;
			const std::vector<std::string> splitVector = utils::string::split(dpAsString, ".");
			if (splitVector.empty()) return;
			if (splitVector.at(0) != percentString) return;
		}
		if (static_cast<bool>(allZeroesRegex(dpAsString))) return;
		percent->setString(dpAsString.c_str());
	}
	void loadFromLevel(GJGameLevel* level) {
		LevelCell::loadFromLevel(level);
		if (!getBool("enabled") || getBool("ignoreLevelCell")) return;
		MyLevelCell::applyDecimalPercentage(level);
	}
};

class $modify(MyLevelPage, LevelPage) {
	static void onModify(auto& self) {
		(void) self.setHookPriority("LevelPage::updateDynamicPage", -3999);
	}
	void updateDynamicPage(GJGameLevel* level) {
		LevelPage::updateDynamicPage(level);
		if (!getBool("enabled")) return;
		if (!level || level->isPlatformer()) return;
		if (CCLabelBMFont* normal = getLabelByID(this, "normal-progress-label")) {
			if (static_cast<std::string>(normal->getString()).starts_with("100") && getBool("ignoreHundredPercent")) return;
			const std::string& dpAsString = decimalPercentAsString(level, false, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			const float dpAsFloat = utils::numFromString<float>(dpNoPercent).unwrapOr(-1.f);
			if (dpAsFloat <= 0.f || static_cast<int64_t>(dpAsFloat) != level->m_normalPercent.value()) return;
			normal->setString(dpAsString.c_str());
		}
		if (CCLabelBMFont* practice = getLabelByID(this, "practice-progress-label")) {
			if (static_cast<std::string>(practice->getString()).starts_with("100") && getBool("ignoreHundredPercent")) return;
			const std::string& dpAsString = decimalPercentAsString(level, true, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			const float dpAsFloat = utils::numFromString<float>(dpNoPercent).unwrapOr(-1.f);
			if (dpAsFloat <= 0.f || static_cast<int64_t>(dpAsFloat) != level->m_practicePercent) return;
			practice->setString(dpAsString.c_str());
		}
	}
};

class $modify(MyPlayLayer, PlayLayer) {
	static void onModify(auto& self) {
		(void) self.setHookPriority("PlayLayer::updateProgressbar", -3999);
		// DO NOT SET A HOOK PRIO FOR PlayLayer::showNewBest
	}
	std::string formatCurrentPercentInPlayLayer() {
		return fmt::format("{:.{}f}%", this->getCurrentPercent(), getDecimalPlaces());
	}
	void showNewBest(bool p0, int p1, int p2, bool p3, bool p4, bool p5) {
		PlayLayer::showNewBest(p0, p1, p2, p3, p4, p5);
		if (!getBool("enabled") || !m_level || m_level->isPlatformer()) return;
		if (dst) {
			if (dst->getSettingValue<bool>("enabled") && dst->getSettingValue<bool>("accuratePercent")) return;
		}
		Loader::get()->queueInMainThread([this]{
			for (CCNode* child : CCArrayExt<CCNode*>(this->getChildren())) {
				if (child->getZOrder() != 100) continue;
				for (CCNode* grandchild : CCArrayExt<CCNode*>(child->getChildren())) {
					const auto label = typeinfo_cast<CCLabelBMFont*>(grandchild);
					if (!label) continue;
					const auto& labelString = static_cast<std::string>(label->getString());
					if (!labelString.ends_with('%')) continue;
					if (getBool("logging")) log::info("\ndst: {}\nlabel->getString(): {}\nlabel->getString().ends_with('%'): {}", dst != nullptr, labelString, labelString.ends_with('%'));
					if (!dst) return label->setString(formatCurrentPercentInPlayLayer().c_str());
					if (!dst->getSettingValue<bool>("enabled")) return label->setString(fmt::format("{}%", roundPercentage(getPercentageForLevel(m_level, false))).c_str());
					return label->setString(formatCurrentPercentInPlayLayer().c_str());
				}
			}
		});
	}
	void updateProgressbar() {
		PlayLayer::updateProgressbar();
		if (!getBool("enabled") || getBool("ignorePercentageLabel") || !m_level || !m_percentageLabel) return;
		const std::string& percentLabelText = m_percentageLabel->getString();
		auto match = fuckassPercentageRegex(percentLabelText);
		if (!match || match.size() < 1) return; // log::info("bruh wtffffffff: match.size() {}", match.size());
		std::string newBestSeparator = match.get<1>().to_string();
		std::string possiblyNewBest = match.get<2>().to_string();
		if (newBestSeparator.empty() || possiblyNewBest.empty() || !possiblyNewBest.ends_with("%")) return;
		if (getBool("logging")) log::info("=== PERCENTAGE LABEL DEBUG INFO ===\nmatch.get<1>().to_string() [newBestSeparator]: {}\nmatch.get<2>().to_string() [possiblyNewBest]: {}", newBestSeparator, possiblyNewBest);
		std::string newBestWithoutPercent = possiblyNewBest;
		newBestWithoutPercent.pop_back();
		auto numFromString = utils::numFromString<int64_t>(newBestWithoutPercent);
		if (numFromString.isErr()) return;
		if (numFromString.unwrap() != m_level->m_normalPercent.value() && !m_isPracticeMode) return;
		if (numFromString.unwrap() != m_level->m_practicePercent && m_isPracticeMode && !m_isTestMode) return;
		if (utils::numFromString<float>(newBestWithoutPercent).unwrapOr(-1.f) <= 0.f) return;
		m_percentageLabel->setString(geode::utils::string::replace(percentLabelText, fmt::format("{}{}", newBestSeparator, possiblyNewBest), fmt::format("{}{}", newBestSeparator, decimalPercentAsString(m_level, m_isPracticeMode))).c_str());
	}
};

class $modify(MyEditLevelLayer, EditLevelLayer) {
	static void onModify(auto& self) {
		if (marioMastrMod) (void) self.setHookPriorityAfterPost("EditLevelLayer::init", MARIOMASTR);
		else (void) self.setHookPriority("EditLevelLayer::init", -3999);
	}
	bool init(GJGameLevel* level) {
		if (!EditLevelLayer::init(level)) return false;
		if (!marioMastrMod || getBool("ignoreEditLevelLayer")) return true;
		if (CCLabelBMFont* normal = getLabelByID(this, "normal-mode-percentage"); normal && !(static_cast<std::string>(normal->getString()).starts_with("100") && getBool("ignoreHundredPercent"))) {
			const std::string& dpAsString = decimalPercentAsString(level, false, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			const float dpAsFloat = utils::numFromString<float>(dpNoPercent).unwrapOr(-1.f);
			if (dpAsFloat > 0.f && static_cast<int64_t>(dpAsFloat) == level->m_normalPercent.value()) normal->setString(dpAsString.c_str());
		}
		if (CCLabelBMFont* practice = getLabelByID(this, "practice-mode-percentage"); practice && !(static_cast<std::string>(practice->getString()).starts_with("100") && getBool("ignoreHundredPercent"))) {
			const std::string& dpAsString = decimalPercentAsString(level, true, true);
			std::string dpNoPercent = dpAsString;
			dpNoPercent.pop_back();
			const float dpAsFloat = utils::numFromString<float>(dpNoPercent).unwrapOr(-1.f);
			if (dpAsFloat > 0.f && static_cast<int64_t>(dpAsFloat) == level->m_practicePercent) practice->setString(dpAsString.c_str());
		}
		return true;
	}
};
