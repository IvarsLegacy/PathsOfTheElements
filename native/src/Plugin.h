// Pfade der Elemente - shared declarations of the SKSE plugin (Pfade.dll)
// GPL-3.0 (CommonLibSSE-NG). One DLL for Skyrim SE 1.5.97 and AE 1.6.x through the Address Library.
#pragma once

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/spdlog.h>

#include <map>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace PF
{
	inline constexpr const char* kEsp = "Pfade.esp";
	inline constexpr const char* kVersion = "1.1.0";
	inline constexpr const char* kIni = "Data/SKSE/Plugins/Pfade.ini";
	inline constexpr const char* kTree = "Data/SKSE/Plugins/Pfade/tree.json";

	// local form IDs in Pfade.esp (esp/EspBuilder/Program.cs)
	namespace Id
	{
		inline constexpr RE::FormID HitFire = 0x820, HitFrost = 0x821, HitShock = 0x822;
		inline constexpr RE::FormID Burn = 0x823, BurnLong = 0x824, Chill = 0x825, Freeze = 0x826, Shock = 0x827;
		inline constexpr RE::FormID ViewPower = 0x828, TrainerInfo = 0x842, OwnKeyword = 0x850;
	}

	template <class T>
	T* EspForm(RE::FormID local)
	{
		auto dh = RE::TESDataHandler::GetSingleton();
		return dh ? dh->LookupForm<T>(local, kEsp) : nullptr;
	}
	inline bool PluginLoaded(std::string_view name)
	{
		auto dh = RE::TESDataHandler::GetSingleton();
		return dh && (dh->LookupLoadedModByName(name) || dh->LookupLoadedLightModByName(name));
	}
	void Notify(const std::string& text);
	std::recursive_mutex& Lock();

	enum class Elem { Fire = 0, Frost = 1, Shock = 2 };

	// Settings.cpp - Pfade.ini, read once at load
	struct Settings
	{
		float damageScale = 1.0f;        // [Balance] all bonuses of the tree x this
		bool  hitHook = true;            // [Combat] conversion and weapon bonuses (hook in the hit calculation)
		bool  visuals = true;            // [Visuals] the element on bow, hand and arrow
		int   forceElem = -1;            // [Visuals] TestElement = fire | frost | shock (tests only, not in the shipped ini): show it without a conversion
		std::string uiHost = "auto";     // [UI] Host = auto | prisma | magelight
		std::unordered_map<std::string, float> testStats;  // [Test] key = value (tests only, not in the shipped ini): added to the tree's stats
		float burnShare = 0.20f;         // [Ailments] burn per second = share of the fire hit
		float burnMin = 5.0f;
		float chillFactor = 200.0f, chillMin = 10.0f, chillMax = 40.0f;
		float freezeFactor = 300.0f, freezeDecay = 20.0f, freezeImmune = 8.0f, freezeBossMult = 0.5f;
		float shockFactor = 100.0f, shockMin = 5.0f, shockMax = 20.0f, shockSeconds = 8.0f;
		float chainRadius = 560.0f, chainShare = 0.5f;
		float goldPerRing = 50.0f, keystoneGold = 2000.0f, classChangeGold = 5000.0f;
	};
	const Settings& Cfg();
	void LoadSettings();
	void ReloadMcmSettings(bool atStart);  // the MCM page's values (Data\MCM\...\Pfade.ini)

	namespace Tree
	{
		struct Node
		{
			std::string id, type, name, trainer, desc, needs, icon, elem;
			float x = 0, y = 0;
			std::vector<std::string> links;
			std::map<std::string, float> fx;
			RE::FormID perk = 0;  // local id in Pfade.esp
			int minLevel = 0;
		};
		struct Trainer
		{
			std::string id, name, place;
			RE::FormID npc = 0;  // base NPC (resolved)
			std::vector<std::string> classes;
		};
		struct Class
		{
			std::string id, name, start, desc;
		};

		bool LoadData();  // tree.json, after kDataLoaded
		const std::vector<Node>&    Nodes();
		const std::vector<Trainer>& Trainers();
		const std::vector<Class>&   Classes();
		const Node*    FindNode(const std::string& id);
		const Trainer* FindTrainer(const std::string& id);
		const Trainer* TrainerOfNpc(RE::FormID base);

		// player state
		std::string ClassId();
		bool Learned(const std::string& id);
		int  EarnedPoints();  // level - 1
		int  FreePoints();
		int  GoldCost(const Node& n);
		int  Ring(const std::string& id);  // distance to the class start (-1 unknown)
		bool CanReach(const std::string& id);  // next to a learned node
		bool TrainerDead(const std::string& trainerId);  // his NPC is dead (not found = alive)
		bool CanTeach(const Node& n, const std::string& trainerId);  // his own node, or a dead trainer's node taken over (user 27.12.)
		std::string LearnError(const std::string& id, const std::string& trainer);  // "" = can learn
		std::string Learn(const std::string& id, const std::string& trainer);      // "" = ok, else why not
		std::string Unlearn(const std::string& id, const std::string& trainer);
		std::string ChooseClass(const std::string& cls, const std::string& trainer);
		float Stat(const std::string& key);  // sum of fx of learned nodes x damage scale (flags: 0/1)
		bool  SoulcoreLoaded();
		void  ApplyPerks();  // give / take the hidden perks of the learned nodes, then ApplyValues
		void  ApplyValues(); // life, stamina, armour, resistances ... as permanent modifiers (difference to what is applied)

		void OnSave(SKSE::SerializationInterface* s);
		void OnLoad(SKSE::SerializationInterface* s, std::uint32_t version, std::uint32_t length);
		void OnRevert();
	}

	namespace Combat
	{
		void Install();          // hit hook (plugin load)
		void RegisterEvents();   // hit / death events (data loaded)
		void Reset();            // load / revert: forget the ailment table
	}

	namespace Visuals
	{
		void Init();         // data loaded: find the game's own element effects
		void OnGameReady();  // load / new game: animation events of the player, glow if a weapon is drawn
		void Refresh();      // the tree changed: the element on the weapon may be another
	}

	namespace UI
	{
		void Init();                               // data loaded
		void Open(const std::string& trainerId);   // "" = only look
		bool IsOpen();
		void RegisterEvents();                     // power cast, trainer dialogue end
		void OnLanguage();                         // Polyglot changed the language: send the table, redraw
	}

	// Lang.cpp - Polyglot (soft dependency): T() = translation or the English text itself
	namespace Lang
	{
		void OnPostLoad();
		void OnDataLoaded();
		const char* T(const char* english);
		std::string Table();                       // JSON table of the language in effect, "{}" without Polyglot
	}
	// a message for the tree page: English template with {0}, {1} ... and its values, joined by \x1f (the page translates)
	inline std::string Msg(std::string tpl, std::initializer_list<std::string> args)
	{
		for (auto& a : args) { tpl += '\x1f'; tpl += a; }
		return tpl;
	}
}
