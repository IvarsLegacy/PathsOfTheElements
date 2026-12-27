// Pfade der Elemente - translations through Polyglot (In-Game Translation Framework), a soft dependency.
// Without Polyglot everything stays English. With it: SKSE\Plugins\Polyglot\Pfade\<LANG>.json, key = the English text.
// The tree page gets the whole table (setLang) and looks texts up itself; the DLL renames its own forms (spell and effect
// names, effect descriptions, the dialogue line) live. The trainer's spoken answer stays as it is in Pfade.esp.
#include "Plugin.h"
#include "PolyglotAPI.h"

namespace PF::Lang
{
	namespace
	{
		constexpr const char* kMod = "Pfade";
		Polyglot::IV1* g_tf = nullptr;
		bool g_dataLoaded = false;

		struct Named { RE::FormID id; std::string name, desc; bool hasDesc; };
		std::vector<Named> g_forms;  // English originals from Pfade.esp, read once at data loaded

		void ApplyForms()
		{
			if (!g_dataLoaded) return;
			for (auto& f : g_forms) {
				auto form = EspForm<RE::TESForm>(f.id);
				if (!form) continue;
				if (auto fn = form->As<RE::TESFullName>()) fn->fullName = T(f.name.c_str());
				if (f.hasDesc) if (auto mgef = form->As<RE::EffectSetting>()) mgef->magicItemDescription = T(f.desc.c_str());
			}
		}

		void OnLanguage(const char*, const char* language, void*)  // main thread
		{
			spdlog::info("language for Pfade: {}", language ? language : "?");
			ApplyForms();
			UI::OnLanguage();
		}
	}

	const char* T(const char* english)
	{
		if (!english || !*english || !g_tf) return english;
		const char* t = g_tf->Translate(kMod, english);
		return t && *t ? t : english;
	}
	std::string Table()
	{
		const char* j = g_tf ? g_tf->GetTableJson(kMod) : nullptr;
		return j && *j ? j : "{}";
	}

	void OnPostLoad()
	{
		g_tf = Polyglot::Get();
		if (!g_tf) { spdlog::info("Polyglot not installed - texts stay English"); return; }
		g_tf->Register(kMod, "Paths of the Elements", "MCM page", OnLanguage, nullptr);  // the MCM page uses SkyUI $ texts
		spdlog::info("registered with Polyglot (language now {})", g_tf->GetLanguage(kMod));
	}

	void OnDataLoaded()
	{
		// spells 0x820-0x828, effects 0x810-0x819, the dialogue topic 0x841 (esp/EspBuilder/Program.cs)
		std::vector<RE::FormID> ids;
		for (RE::FormID i = 0x810; i <= 0x819; ++i) ids.push_back(i);
		for (RE::FormID i = 0x820; i <= 0x828; ++i) ids.push_back(i);
		ids.push_back(0x841);
		for (auto id : ids) {
			auto form = EspForm<RE::TESForm>(id);
			if (!form) continue;
			Named n{ id, {}, {}, false };
			if (auto fn = form->As<RE::TESFullName>()) n.name = fn->fullName.c_str();
			if (auto mgef = form->As<RE::EffectSetting>(); mgef && !mgef->magicItemDescription.empty()) {
				n.desc = mgef->magicItemDescription.c_str();
				n.hasDesc = true;
			}
			if (!n.name.empty() || n.hasDesc) g_forms.push_back(std::move(n));
		}
		g_dataLoaded = true;
		if (g_tf) ApplyForms();
	}
}
