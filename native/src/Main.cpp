// Pfade der Elemente - SKSE entry point
#include "Plugin.h"

#include <spdlog/sinks/basic_file_sink.h>

namespace PF
{
	std::recursive_mutex& Lock()
	{
		static std::recursive_mutex m;
		return m;
	}
	void Notify(const std::string& text)
	{
		using Fn = void(const char*, const char*, bool);
		static REL::Relocation<Fn> debugNotification{ RELOCATION_ID(52050, 52933) };  // the Debug.Notification queue (SE, AE)
		debugNotification(text.c_str(), nullptr, false);
	}
}

namespace
{
	using namespace PF;

	void GivePower()
	{
		auto pc = RE::PlayerCharacter::GetSingleton();
		auto power = EspForm<RE::SpellItem>(Id::ViewPower);
		if (pc && power && !pc->HasSpell(power)) pc->AddSpell(power);
	}

	void OnGameReady()
	{
		ReloadMcmSettings(false);
		Combat::Reset();
		Tree::ApplyPerks();
		GivePower();
		Visuals::OnGameReady();
	}

	// the MCM page closed (PF_MCM.psc sends this ModEvent): read its values again
	struct McmSink : RE::BSTEventSink<SKSE::ModCallbackEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
		{
			if (e && e->eventName == "Pfade_SettingsChanged") ReloadMcmSettings(false);
			return RE::BSEventNotifyControl::kContinue;
		}
	} g_mcm;

	void OnMessage(SKSE::MessagingInterface::Message* m)
	{
		if (!m) return;
		switch (m->type) {
		case SKSE::MessagingInterface::kPostLoad:
			Lang::OnPostLoad();
			break;
		case SKSE::MessagingInterface::kDataLoaded:
			if (!PluginLoaded(kEsp)) { spdlog::error("Pfade.esp is not active - Pfade stays off"); return; }
			Tree::LoadData();
			Combat::RegisterEvents();
			Visuals::Init();
			UI::Init();
			UI::RegisterEvents();
			Lang::OnDataLoaded();
			if (auto src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&g_mcm);
			spdlog::info("Pfade ready (Soulcore {})", Tree::SoulcoreLoaded() ? "found" : "not installed");
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			OnGameReady();
			break;
		default:
			break;
		}
	}

	void OnSave(SKSE::SerializationInterface* s) { Tree::OnSave(s); }
	void OnLoad(SKSE::SerializationInterface* s)
	{
		std::uint32_t type, version, length;
		while (s->GetNextRecordInfo(type, version, length)) {
			if (type == 'TREE') Tree::OnLoad(s, version, length);
		}
	}
	void OnRevert(SKSE::SerializationInterface*) { Tree::OnRevert(); Combat::Reset(); }

	void SetupLog()
	{
		auto dir = SKSE::log::log_directory();
		if (!dir) return;
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "Pfade.log").string(), true);
		auto log = std::make_shared<spdlog::logger>("Pfade", std::move(sink));
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		log->set_pattern("[%H:%M:%S] [%l] %v");
		spdlog::set_default_logger(std::move(log));
	}
}

using namespace std::literals;
#ifndef PFADE_BUILD17  // the 1.7 build: the library writes the plugin info itself (xmake rule)
SKSEPluginInfo(
	.Version = { 1, 0, 2, 0 },
	.Name = "Pfade"sv,
	.Author = "LencevioX"sv,
	.SupportEmail = ""sv,
	.StructCompatibility = SKSE::StructCompatibility::Independent,
	.RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary
)
#endif

extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface* skse)
{
	if (skse->IsEditor() || REL::Module::IsVR()) return false;
	SKSE::Init(skse);
	SetupLog();
#ifdef PFADE_BUILD17
	if (REL::Module::get().version() < REL::Version(1, 7, 0, 0)) {
		spdlog::error("this Pfade.dll is the beta for Skyrim 1.7, the game is {} - use the DLL of the main file", REL::Module::get().version().string());
		return false;
	}
#else
	if (REL::Module::get().version() >= REL::Version(1, 7, 0, 0)) {
		spdlog::error("Pfade 1.0 is built for Skyrim 1.5.97 and 1.6.x, the game is {} - Pfade stays off", REL::Module::get().version().string());
		return false;
	}
#endif
	LoadSettings();
	Combat::Install();
	auto serial = SKSE::GetSerializationInterface();
	serial->SetUniqueID('PFAD');
	serial->SetSaveCallback(OnSave);
	serial->SetLoadCallback(OnLoad);
	serial->SetRevertCallback(OnRevert);
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	spdlog::info("Pfade {} loaded (game {})", kVersion, REL::Module::get().version().string());
	return true;
}
