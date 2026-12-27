// Pfade - Pfade.ini (read once when the game starts; missing values keep the defaults in Plugin.h)
#include "Plugin.h"

#include <SimpleIni.h>

namespace PF
{
	namespace { Settings g_cfg; }
	const Settings& Cfg() { return g_cfg; }

	void LoadSettings()
	{
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile(kIni) < 0) { spdlog::info("Pfade.ini not found - defaults"); return; }
		auto F = [&](const char* sec, const char* key, float& v) { v = static_cast<float>(ini.GetDoubleValue(sec, key, v)); };
		F("Balance", "DamageScale", g_cfg.damageScale);
		g_cfg.hitHook = ini.GetBoolValue("Combat", "HitHook", g_cfg.hitHook);
		g_cfg.visuals = ini.GetBoolValue("Visuals", "Enable", g_cfg.visuals);
		if (const std::string te = ini.GetValue("Visuals", "TestElement", ""); !te.empty()) g_cfg.forceElem = te == "fire" ? 0 : (te == "frost" ? 1 : (te == "shock" ? 2 : -1));
		g_cfg.uiHost = ini.GetValue("UI", "Host", g_cfg.uiHost.c_str());
		for (auto& c : g_cfg.uiHost) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		F("Ailments", "BurnShare", g_cfg.burnShare);
		F("Ailments", "BurnMin", g_cfg.burnMin);
		F("Ailments", "ChillFactor", g_cfg.chillFactor);
		F("Ailments", "ChillMin", g_cfg.chillMin);
		F("Ailments", "ChillMax", g_cfg.chillMax);
		F("Ailments", "FreezeFactor", g_cfg.freezeFactor);
		F("Ailments", "FreezeDecay", g_cfg.freezeDecay);
		F("Ailments", "FreezeImmune", g_cfg.freezeImmune);
		F("Ailments", "FreezeBossMult", g_cfg.freezeBossMult);
		F("Ailments", "ShockFactor", g_cfg.shockFactor);
		F("Ailments", "ShockMin", g_cfg.shockMin);
		F("Ailments", "ShockMax", g_cfg.shockMax);
		F("Ailments", "ShockSeconds", g_cfg.shockSeconds);
		F("Ailments", "ChainRadius", g_cfg.chainRadius);
		F("Ailments", "ChainShare", g_cfg.chainShare);
		F("Cost", "GoldPerRing", g_cfg.goldPerRing);
		F("Cost", "KeystoneGold", g_cfg.keystoneGold);
		F("Cost", "ClassChangeGold", g_cfg.classChangeGold);
		spdlog::info("Pfade.ini: DamageScale {}, HitHook {}, UI {}", g_cfg.damageScale, g_cfg.hitHook, g_cfg.uiHost);
	}
}
