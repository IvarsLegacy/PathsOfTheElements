// Pfade - the tree page (Data\PrismaUI\views\Pfade\index.html), shown by Prisma UI or Magelight UI (same page; pattern of
// Legende's Prisma.cpp and SMC's ui.cpp). Opened by
//   - the lesser power "Contemplate the Paths" (look only), or
//   - the end of the trainer line "Teach me your path." (Pfade.esp 0x842): learn / unlearn that trainer's nodes, pick a class.
// The page sends pfSend("close" | "back" | "learn:<id>" | "unlearn:<id>" | "class:<id>"); actions run on the game thread.
// Esc rule for every web menu (user, 25.12.): Escape is read natively (Prisma never hands it to the page) and if the page
// does not answer within 0.8 s the DLL closes the window itself.
#include "Plugin.h"
#include "PrismaUI_API.h"
#include "MagelightUI_API.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <thread>

#include <nlohmann/json.hpp>

namespace PF::UI
{
	using json = nlohmann::json;
	namespace
	{
		PRISMA_UI_API::IVPrismaUI1* prisma = nullptr;
		PrismaView                  view = 0;
		namespace ML = MAGELIGHT_API;
		const ML::MagelightApi4* ml = nullptr;
		ML::ModId                mlMod = 0;
		ML::ViewId               mlView = 0;
		std::atomic<bool>        ready = false;
		std::atomic<bool>        open = false;
		std::string              g_trainer, g_message;
		std::atomic<std::uint32_t> g_escGen = 0, g_answered = 0;
		int                      g_stickDir = 0;  // 0 centre, 1 up, 2 down, 3 left, 4 right

		void UiInvoke(const std::string& js)
		{
			if (prisma) { if (prisma->IsValid(view)) prisma->Invoke(view, js.c_str()); }
			else if (ml && mlView) ml->InvokeJS(mlView, js.c_str());
		}
		void UiShowFocus(const std::string& js)
		{
			if (prisma) {
				if (!prisma->IsValid(view)) return;
				prisma->Show(view);
				prisma->Invoke(view, js.c_str());
				prisma->Focus(view, true);
			} else if (ml && mlView) {
				ml->ShowView(mlView, true);
				ml->InvokeJS(mlView, js.c_str());
				if (ml->RequestUIMode(mlView, ML::kUIModeFlagPause) != ML::Result::Ok) spdlog::warn("Magelight UI refused the tree: another page holds the UI");
			}
		}
		void UiHide()
		{
			if (prisma) { if (prisma->IsValid(view)) { prisma->Unfocus(view); prisma->Hide(view); } }
			else if (ml && mlView) { ml->ReleaseUIMode(mlMod); ml->ShowView(mlView, false); }
		}

		std::string Build()
		{
			std::scoped_lock l(Lock());
			auto pc = RE::PlayerCharacter::GetSingleton();
			auto gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);
			int goldCount = 0;
			if (pc && gold) {
				auto inv = pc->GetInventoryCounts([gold](RE::TESBoundObject& o) { return &o == gold; });
				if (auto it = inv.find(gold); it != inv.end()) goldCount = it->second;
			}
			json j;
			const auto tr = Tree::FindTrainer(g_trainer);
			j["mode"] = tr ? "trainer" : "view";
			if (tr) j["trainer"] = { { "id", tr->id }, { "name", tr->name }, { "place", tr->place }, { "classes", tr->classes } };
			j["cls"] = Tree::ClassId();
			j["points"] = Tree::FreePoints();
			j["earned"] = Tree::EarnedPoints();
			j["gold"] = goldCount;
			j["level"] = pc ? static_cast<int>(pc->GetLevel()) : 1;
			j["soulcore"] = Tree::SoulcoreLoaded();
			j["classCost"] = static_cast<int>(Cfg().classChangeGold);
			j["message"] = g_message;
			json cls = json::array();
			for (auto& c : Tree::Classes()) cls.push_back({ { "id", c.id }, { "name", c.name }, { "start", c.start }, { "desc", c.desc } });
			j["classes"] = cls;
			json nodes = json::array();
			for (auto& n : Tree::Nodes()) {
				auto t = Tree::FindTrainer(n.trainer);
				const bool learned = Tree::Learned(n.id);
				json o = { { "id", n.id }, { "name", n.name }, { "type", n.type }, { "x", n.x }, { "y", n.y }, { "links", n.links }, { "desc", n.desc },
					{ "trainer", n.trainer }, { "trainerName", t ? t->name : "" }, { "trainerDead", t && Tree::TrainerDead(t->id) }, { "place", t ? t->place : "" }, { "learned", learned },
					{ "cost", Tree::GoldCost(n) }, { "minLevel", n.minLevel }, { "requires", n.needs }, { "icon", n.icon }, { "elem", n.elem } };
				if (tr) {
					const auto why = learned ? std::string() : Tree::LearnError(n.id, tr->id);
					o["canLearn"] = !learned && why.empty();
					o["canUnlearn"] = learned && n.type != "start" && Tree::CanTeach(n, tr->id);
					o["why"] = why;
				}
				nodes.push_back(std::move(o));
			}
			j["nodes"] = nodes;
			return j.dump();
		}
		void Render()
		{
			const std::string js = "render(" + Build() + ");";
			SKSE::GetTaskInterface()->AddUITask([js] { if (open) UiInvoke(js); });
		}
		void Close()
		{
			Visuals::Refresh();  // learned or unlearned a conversion: the weapon may carry another element now
			open = false;
			{
				std::scoped_lock l(Lock());  // a learn command may still read it on the game thread
				g_trainer.clear();
			}
			UiHide();
		}

		void OnCommand(const char* arg)
		{
			g_answered = g_escGen.load();  // the page is alive
			const std::string c = arg ? arg : "";
			SKSE::GetTaskInterface()->AddTask([c] {
				if (c == "close" || c == "back") { SKSE::GetTaskInterface()->AddUITask([] { Close(); }); return; }
				if (c == "ping") return;
				std::scoped_lock l(Lock());
				if (!open || g_trainer.empty()) return;  // closed meanwhile, or only looking: nothing to learn
				std::string r;
				if (c.starts_with("learn:")) r = Tree::Learn(c.substr(6), g_trainer);
				else if (c.starts_with("unlearn:")) r = Tree::Unlearn(c.substr(8), g_trainer);
				else if (c.starts_with("class:")) r = Tree::ChooseClass(c.substr(6), g_trainer);
				g_message = r;
				Render();
			});
		}
		void OnPageLog(const char* m) { spdlog::info("page: {}", m ? m : ""); }

		void ArmEscape()
		{
			const std::uint32_t gen = ++g_escGen;
			std::thread([gen] {
				std::this_thread::sleep_for(std::chrono::milliseconds(800));
				if (g_answered.load() >= gen || !open) return;
				SKSE::GetTaskInterface()->AddUITask([gen] {
					if (g_answered.load() >= gen || !open) return;
					spdlog::warn("tree page did not answer Esc / B - closed by the DLL");
					Close();
				});
			}).detach();
		}
		void Pad(const char* act)
		{
			const std::string a = act;
			SKSE::GetTaskInterface()->AddUITask([a] { if (open) UiInvoke("padInput('" + a + "');"); });
		}
		struct InputSink : RE::BSTEventSink<RE::InputEvent*>
		{
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* ev, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!ev || !open) return RE::BSEventNotifyControl::kContinue;
				for (auto e = *ev; e; e = e->next) {
					// left stick moves like the D-pad: one step each time it is pushed out past 0.6 (no repeat while held)
					if (auto s = e->AsThumbstickEvent(); s && s->GetIDCode() == RE::ThumbstickEvent::InputTypes::kLeftThumbstick) {
						const float x = s->xValue, y = s->yValue;
						const int dir = std::abs(x) < 0.6f && std::abs(y) < 0.6f ? 0 : (std::abs(x) > std::abs(y) ? (x > 0 ? 4 : 3) : (y > 0 ? 1 : 2));
						if (dir != g_stickDir) {
							g_stickDir = dir;
							if (dir) Pad(dir == 1 ? "up" : dir == 2 ? "down" : dir == 3 ? "left" : "right");
						}
						continue;
					}
					auto b = e->AsButtonEvent();
					if (!b || !b->IsDown()) continue;
					if (e->GetDevice() == RE::INPUT_DEVICE::kKeyboard && b->GetIDCode() == 0x01) {
						if (prisma) Pad("b");  // Prisma keeps Escape from the page; Magelight hands it over itself
						ArmEscape();
					} else if (e->GetDevice() == RE::INPUT_DEVICE::kGamepad) {
						const auto code = b->GetIDCode();
						if (code == 0x2000 || code == 0x0010 || code == 0x0020) { Pad("b"); ArmEscape(); }   // B, Start, Back
						else if (code == 0x1000) Pad("a");
						else if (code == 0x4000) Pad("x");   // forget the selected node
						else if (code == 0x8000) Pad("y");   // choose / change class (asks twice)
						else if (code == 0x0001) Pad("up");
						else if (code == 0x0002) Pad("down");
						else if (code == 0x0004) Pad("left");
						else if (code == 0x0008) Pad("right");
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_input;

		void MlPost(const char* arg, void (*fn)(const char*))
		{
			struct Job { std::string text; void (*fn)(const char*); };
			auto job = new Job{ arg ? arg : "", fn };
			if (ml->PostGameTask([](void* u) { std::unique_ptr<Job> j(static_cast<Job*>(u)); j->fn(j->text.c_str()); }, job) != ML::Result::Ok) delete job;
		}
		void MlEvent(const ML::EventData* e, void*)
		{
			if (!e || e->view != mlView) return;
			if (e->type == ML::Event::ViewDomReady) { ready = true; spdlog::info("tree view ready (Magelight UI)"); }
			else if (e->type == ML::Event::ViewLoadFailed) spdlog::error("Magelight UI could not load the tree: {}", e->detail ? e->detail : "");
			else if (e->type == ML::Event::UIModeExited && open) { open = false; g_trainer.clear(); ml->ShowView(mlView, false); }
		}
		bool InitMagelight()
		{
			ml = ML::RequestApi4();
			if (!ml) return false;
			ML::ModDesc md{};
			md.size = sizeof(md);
			md.modId = "Pfade";
			md.displayName = "Paths of the Elements";
			md.modVersion = ML::PackVersion(1, 1, 0);
			md.minHostVersion = ML::PackVersion(1, 0, 0);
			md.callbackThread = ML::CallbackThread::GameThread;
			md.onEvent = MlEvent;
			if (ml->RegisterMod(&md, &mlMod) != ML::Result::Ok) { spdlog::warn("Magelight UI did not register Pfade"); ml = nullptr; return false; }
			wchar_t exe[MAX_PATH]{};
			GetModuleFileNameW(nullptr, exe, MAX_PATH);
			const auto page = (std::filesystem::path(exe).parent_path() / L"Data" / L"PrismaUI" / L"views" / L"Pfade" / L"index.html").u8string();
			ML::ViewDesc vd{};
			vd.size = sizeof(vd);
			vd.name = "tree";
			vd.htmlPath = reinterpret_cast<const char*>(page.c_str());
			vd.fullscreen = true;
			vd.startVisible = false;
			vd.layer = ML::Layer::Panel;
			if (ml->CreateViewEx(mlMod, &vd, &mlView) != ML::Result::Ok) { spdlog::error("Magelight UI could not create the tree view"); ml = nullptr; return false; }
			ml->RegisterJSListenerEx(mlView, "pfSend", [](ML::ViewId, const char* a, void*) { MlPost(a, OnCommand); }, nullptr);
			ml->RegisterJSListenerEx(mlView, "pageLog", [](ML::ViewId, const char* a, void*) { MlPost(a, OnPageLog); }, nullptr);
			ml->SetEscapeCapture(mlView, true);
			spdlog::info("tree runs on Magelight UI {}", ml->hostVersion);
			return true;
		}

		// ------------------------------------------------------------ opening: power and trainer line
		struct CastSink : RE::BSTEventSink<RE::TESSpellCastEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* e, RE::BSTEventSource<RE::TESSpellCastEvent>*) override
			{
				if (!e || !e->object || !e->object->IsPlayerRef()) return RE::BSEventNotifyControl::kContinue;
				auto power = EspForm<RE::SpellItem>(Id::ViewPower);
				if (power && e->spell == power->GetFormID()) Open("");
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_cast;
		struct TopicSink : RE::BSTEventSink<RE::TESTopicInfoEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent* e, RE::BSTEventSource<RE::TESTopicInfoEvent>*) override
			{
				if (!e || !e->speakerRef || !e->type.any(RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd)) return RE::BSEventNotifyControl::kContinue;
				auto info = RE::TESDataHandler::GetSingleton()->LookupForm(Id::TrainerInfo, kEsp);
				if (!info || e->topicInfoFormID != info->GetFormID()) return RE::BSEventNotifyControl::kContinue;
				auto npc = e->speakerRef->As<RE::Actor>();
				auto base = npc ? npc->GetActorBase() : nullptr;
				auto tr = base ? Tree::TrainerOfNpc(base->GetFormID()) : nullptr;
				if (!tr) { spdlog::warn("trainer line from an unknown NPC"); return RE::BSEventNotifyControl::kContinue; }
				const std::string id = tr->id;
				// the dialogue menu is closing (goodbye line): open the tree a moment later
				std::thread([id] {
					std::this_thread::sleep_for(std::chrono::milliseconds(400));
					SKSE::GetTaskInterface()->AddTask([id] { Open(id); });
				}).detach();
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_topic;
	}

	void Init()
	{
		const auto& host = Cfg().uiHost;
		if (host != "magelight")
			prisma = static_cast<PRISMA_UI_API::IVPrismaUI1*>(PRISMA_UI_API::RequestPluginAPI(PRISMA_UI_API::InterfaceVersion::V1));
		if (prisma) {
			view = prisma->CreateView("Pfade/index.html", [](PrismaView v) { prisma->Hide(v); ready = true; spdlog::info("tree view ready (Prisma UI)"); });
			prisma->Hide(view);
			prisma->RegisterJSListener(view, "pfSend", OnCommand);
			prisma->RegisterJSListener(view, "pageLog", OnPageLog);
			prisma->SetOrder(view, 8);
		} else if (host == "prisma" || !InitMagelight()) {
			spdlog::warn("neither Prisma UI nor Magelight UI available - the tree page is off");
			return;
		}
		if (auto idm = RE::BSInputDeviceManager::GetSingleton()) idm->AddEventSink(&g_input);
	}

	void RegisterEvents()
	{
		if (auto h = RE::ScriptEventSourceHolder::GetSingleton()) {
			h->AddEventSink<RE::TESSpellCastEvent>(&g_cast);
			h->AddEventSink<RE::TESTopicInfoEvent>(&g_topic);
		}
	}

	void Open(const std::string& trainerId)
	{
		if (!prisma && !ml) { Notify(Lang::T("Paths: the tree needs Prisma UI or Magelight UI.")); return; }
		if (prisma && !ready) { Notify(Lang::T("Paths: the tree is still loading.")); return; }
		{
			std::scoped_lock l(Lock());
			g_trainer = trainerId;
			g_message.clear();
		}
		open = true;
		const std::string js = "setLang(" + Lang::Table() + ");render(" + Build() + ");";
		SKSE::GetTaskInterface()->AddUITask([js] { UiShowFocus(js); });
		spdlog::info("tree opened ({})", trainerId.empty() ? "look" : trainerId);
	}
	bool IsOpen() { return open; }
	void OnLanguage()
	{
		if (!open) return;  // the next Open sends the table anyway
		const std::string js = "setLang(" + Lang::Table() + ");";
		SKSE::GetTaskInterface()->AddUITask([js] { if (open) UiInvoke(js); });
	}
}
