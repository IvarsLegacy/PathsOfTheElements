// Pfade - the look of the element on the player's weapon (0.2). Nothing on the target: the effects sit on bow, hand and arrow.
//
//   weapon drawn        : the weapon carries the element like an enchanted weapon (enchant shader + enchant art of the
//                         game's own fire / frost / shock weapon enchantments), bow and melee
//   bow drawn (aiming)  : the element gathers in the bow hand (casting art of the element's bolt spell)
//   arrow released      : a short burst at the bow (hit art of the bolt spell) and the arrow flies with the element
//                         (casting art attached to the arrow: its particles stay behind as a trail)
//
// The element is the one the tree converts most to (bow or melee), Fire Avatar makes it fire. No conversion = no effect.
// Only vanilla effects (Skyrim.esm), found by their data at load - no hard-coded form IDs, no new files.
// Event driven: equip, animation events of the player (weaponDraw / weaponSheathe / bowDraw / arrowRelease), game load.
// Nothing runs on a timer. [Visuals] Enable=0 in Pfade.ini switches it all off.
#include "Plugin.h"

#include <chrono>
#include <thread>

namespace PF::Visuals
{
	namespace
	{
		struct Look
		{
			RE::TESEffectShader* enchantShader = nullptr;
			RE::BGSArtObject*    enchantArt = nullptr;
			RE::BGSArtObject*    castArt = nullptr;   // hand art of the element's bolt spell
			RE::BGSArtObject*    burstArt = nullptr;  // hit art of the bolt spell
		};
		Look g_look[3];
		bool g_ready = false;
		const char* kKw[3] = { "MagicDamageFire", "MagicDamageFrost", "MagicDamageShock" };
		const char* kName[3] = { "fire", "frost", "shock" };

		// which effects are ours right now (to finish them again)
		std::vector<RE::BGSArtObject*>    g_myArts;
		std::vector<RE::TESEffectShader*> g_myShaders;
		int  g_glowElem = -1;  // element of the glow now on the weapon, -1 none
		bool g_glowBow = false, g_glowFirst = false;
		std::mutex g_mx;

		bool FirstPerson()
		{
			auto cam = RE::PlayerCamera::GetSingleton();
			return cam && cam->IsInFirstPerson();
		}

		bool FromSkyrimEsm(RE::TESForm* f)
		{
			auto file = f ? f->GetFile(0) : nullptr;
			return file && std::string_view(file->GetFilename()) == "Skyrim.esm";
		}

		void FindLooks()
		{
			auto dh = RE::TESDataHandler::GetSingleton();
			if (!dh) return;
			RE::BGSArtObject* anyCast[3]{};
			RE::BGSArtObject* anyHit[3]{};
			int seen[3]{};
			for (auto mg : dh->GetFormArray<RE::EffectSetting>()) {
				if (!mg || !FromSkyrimEsm(mg) || mg->data.primaryAV != RE::ActorValue::kHealth) continue;
				// shock damage also drains magicka: that is the dual value modifier
				const auto arch = mg->GetArchetype();
				if (arch != RE::EffectSetting::Archetype::kValueModifier && arch != RE::EffectSetting::Archetype::kDualValueModifier) continue;
				int e = -1;
				for (int i = 0; i < 3; ++i) if (mg->HasKeywordString(kKw[i])) e = i;
				if (e < 0) continue;
				auto& l = g_look[e];
				const auto& d = mg->data;
				++seen[e];
				if (d.castingArt && !anyCast[e]) anyCast[e] = d.castingArt;
				if (d.hitEffectArt && !anyHit[e]) anyHit[e] = d.hitEffectArt;
				// weapon enchantment: fire and forget, contact
				if (d.castingType == RE::MagicSystem::CastingType::kFireAndForget && d.delivery == RE::MagicSystem::Delivery::kTouch &&
					(d.enchantShader || d.enchantEffectArt)) {
					if (!l.enchantShader || (!l.enchantArt && d.enchantEffectArt)) {
						if (d.enchantShader) l.enchantShader = d.enchantShader;
						if (d.enchantEffectArt) l.enchantArt = d.enchantEffectArt;
					}
				}
				// bolt spell: aimed, fire and forget, with hand art and hit art
				if (d.castingType == RE::MagicSystem::CastingType::kFireAndForget && d.delivery == RE::MagicSystem::Delivery::kAimed &&
					d.castingArt && d.hitEffectArt && !l.castArt) {
					l.castArt = d.castingArt;
					l.burstArt = d.hitEffectArt;
				}
			}
			for (int e = 0; e < 3; ++e) {
				auto& l = g_look[e];
				// no aimed bolt with both arts: take any hand and hit art of the element
				if (!l.castArt) l.castArt = anyCast[e];
				if (!l.burstArt) l.burstArt = anyHit[e] ? anyHit[e] : l.enchantArt;
				spdlog::info("look {}: {} effects", kName[e], seen[e]);
				spdlog::info("look {}: enchant shader {:08X}, enchant art {:08X}, hand art {:08X}, burst art {:08X}", kName[e],
					l.enchantShader ? l.enchantShader->GetFormID() : 0, l.enchantArt ? l.enchantArt->GetFormID() : 0,
					l.castArt ? l.castArt->GetFormID() : 0, l.burstArt ? l.burstArt->GetFormID() : 0);
			}
			g_ready = true;
		}

		int ElemFor(bool bow)
		{
			if (Cfg().forceElem >= 0) return Cfg().forceElem;
			if (Tree::Stat("ks_avatar") > 0) return 0;
			const char* pre = bow ? "conv_bow_" : "conv_melee_";
			float c[3] = { Tree::Stat(std::string(pre) + "fire"), Tree::Stat(std::string(pre) + "frost"), Tree::Stat(std::string(pre) + "shock") };
			int best = c[0] >= c[1] && c[0] >= c[2] ? 0 : (c[1] >= c[2] ? 1 : 2);
			return c[best] > 0 ? best : -1;
		}
		// the weapon in hand: 0 none, 1 bow / crossbow, 2 melee
		int WeaponKind(RE::PlayerCharacter* pc)
		{
			auto w = pc ? pc->GetEquippedObject(false) : nullptr;
			auto weap = w ? w->As<RE::TESObjectWEAP>() : nullptr;
			if (!weap) return 0;
			if (weap->IsBow() || weap->IsCrossbow()) return 1;
			if (weap->IsTwoHandedSword() || weap->IsTwoHandedAxe() || weap->IsOneHandedSword() || weap->IsOneHandedDagger() || weap->IsOneHandedAxe() || weap->IsOneHandedMace()) return 2;
			return 0;
		}
		// the node the drawn weapon hangs on: bows sit in the left hand ("SHIELD"), melee weapons in the right ("WEAPON")
		RE::NiAVObject* WeaponNode(RE::PlayerCharacter* pc, bool bow)
		{
			const bool first = FirstPerson();
			auto root = pc->Get3D(first);
			if (!root) return nullptr;
			return root->GetObjectByName(bow ? "SHIELD" : "WEAPON");
		}

		void Remember(RE::BGSArtObject* a)
		{
			if (a && std::find(g_myArts.begin(), g_myArts.end(), a) == g_myArts.end()) g_myArts.push_back(a);
		}
		void Remember(RE::TESEffectShader* s)
		{
			if (s && std::find(g_myShaders.begin(), g_myShaders.end(), s) == g_myShaders.end()) g_myShaders.push_back(s);
		}

		// finish our effects on the player: the glow (permanent ones) or all
		void FinishOnPlayer(bool onlyPermanent)
		{
			auto pl = RE::ProcessLists::GetSingleton();
			auto pc = RE::PlayerCharacter::GetSingleton();
			if (!pl || !pc) return;
			const auto me = pc->GetHandle().native_handle();
			std::scoped_lock l(g_mx);
			pl->ForEachModelEffect([&](RE::ModelReferenceEffect* fx) {
				if (fx && fx->target.native_handle() == me) {
					for (int e = 0; e < 3; ++e)
						if (fx->artObject && fx->artObject == g_look[e].enchantArt) fx->finished = true;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			pl->ForEachShaderEffect([&](RE::ShaderReferenceEffect* fx) {
				if (fx && fx->target.native_handle() == me) {
					for (int e = 0; e < 3; ++e)
						if (fx->effectData && fx->effectData == g_look[e].enchantShader) fx->finished = true;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			g_glowElem = -1;
		}

		// the weapon carries the element while it is drawn
		void Glow()
		{
			auto pc = RE::PlayerCharacter::GetSingleton();
			if (!g_ready || !pc || !pc->Is3DLoaded()) return;
			const int kind = WeaponKind(pc);
			const bool drawn = pc->AsActorState()->IsWeaponDrawn();
			const int e = (kind && drawn) ? ElemFor(kind == 1) : -1;
			if (e == g_glowElem && (kind == 1) == g_glowBow && FirstPerson() == g_glowFirst) return;
			FinishOnPlayer(true);
			if (e < 0) return;
			auto node = WeaponNode(pc, kind == 1);
			if (!node) { spdlog::info("glow: no weapon node yet"); return; }
			auto& l = g_look[e];
			if (l.enchantShader) pc->ApplyEffectShader(l.enchantShader, -1.0f, nullptr, false, false, node);
			if (l.enchantArt) pc->ApplyArtObject(l.enchantArt, -1.0f, nullptr, false, false, node);
			g_glowElem = e;
			g_glowBow = kind == 1;
			g_glowFirst = FirstPerson();
			static int logged = 0;
			if (logged++ < 10) spdlog::info("glow on: {} on the {} ({})", kName[e], kind == 1 ? "bow" : "melee weapon", FirstPerson() ? "1st person" : "3rd person");
		}

		void Later(int ms, std::function<void()> fn)
		{
			std::thread([ms, fn = std::move(fn)] {
				std::this_thread::sleep_for(std::chrono::milliseconds(ms));
				SKSE::GetTaskInterface()->AddTask(fn);
			}).detach();
		}

		void OnBowDraw()
		{
			auto pc = RE::PlayerCharacter::GetSingleton();
			const int e = ElemFor(true);
			if (e < 0 || !pc) return;
			Glow();  // the bow is in the hand now
			if (FirstPerson()) return;  // the hand art fills the whole screen from up close; the glowing bow is enough there
			auto& l = g_look[e];
			if (auto node = WeaponNode(pc, true); node && l.castArt) pc->ApplyArtObject(l.castArt, 1.6f, nullptr, false, false, node);
		}

		// the newest arrow of the player, a moment after the release
		void DecorateArrow(int e, int triesLeft)
		{
			auto mgr = RE::Projectile::Manager::GetSingleton();
			auto pc = RE::PlayerCharacter::GetSingleton();
			if (!mgr || !pc) return;
			RE::Projectile* best = nullptr;
			float bestAge = 1e9f;
			{
				RE::BSSpinLockGuard guard(mgr->projectileLock);
				for (auto* arr : { &mgr->limited, &mgr->unlimited, &mgr->pending }) {
					for (auto& h : *arr) {
						auto p = h.get();
						if (!p) continue;
						auto& rd = p->GetProjectileRuntimeData();
						if (rd.shooter.get().get() != pc || !rd.ammoSource) continue;
						if (rd.livingTime < bestAge) { bestAge = rd.livingTime; best = p.get(); }
					}
				}
			}
			if (!best || bestAge > 0.5f) {
				if (triesLeft > 0) Later(30, [e, triesLeft] { DecorateArrow(e, triesLeft - 1); });
				return;
			}
			auto& l = g_look[e];
			if (l.castArt) best->ApplyArtObject(l.castArt, 3.0f);
			if (l.enchantShader) best->ApplyEffectShader(l.enchantShader, 3.0f);
			static int logged = 0;
			if (logged++ < 10) spdlog::info("arrow {:08X}: {} trail", best->GetFormID(), kName[e]);
		}

		void OnArrowRelease()
		{
			auto pc = RE::PlayerCharacter::GetSingleton();
			const int e = ElemFor(true);
			if (e < 0 || !pc) return;
			auto& l = g_look[e];
			if (auto node = WeaponNode(pc, true); node && l.burstArt) pc->ApplyArtObject(l.burstArt, 0.7f, nullptr, false, false, node);
			Later(20, [e] { DecorateArrow(e, 5); });
		}

		struct AnimSink : RE::BSTEventSink<RE::BSAnimationGraphEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const RE::BSAnimationGraphEvent* ev, RE::BSTEventSource<RE::BSAnimationGraphEvent>*) override
			{
				if (!ev || !ev->tag.c_str()) return RE::BSEventNotifyControl::kContinue;
				std::string t = ev->tag.c_str();
				for (auto& ch : t) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
				static int logged = 0;  // the first bow / weapon events of a session, so a test can see the names
				if (logged < 30 && (t.find("bow") != std::string::npos || t.find("arrow") != std::string::npos || t.find("weapon") != std::string::npos)) {
					++logged;
					spdlog::info("anim event: {}", ev->tag.c_str());
				}
				// one bowDraw per draw; bowDrawStart comes twice on top, so it is not used
				if (t == "bowdraw") SKSE::GetTaskInterface()->AddTask([] { OnBowDraw(); });
				else if (t == "arrowrelease") SKSE::GetTaskInterface()->AddTask([] { OnArrowRelease(); });
				else if (t == "weapondraw") Later(700, [] { Glow(); });     // the weapon reaches the hand a moment later
				else if (t == "weaponsheathe") SKSE::GetTaskInterface()->AddTask([] { FinishOnPlayer(true); });
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_anim;

		// the player's animation graphs are built anew after RaceMenu, a werewolf / vampire lord change and similar:
		// listen again then (adding a sink that is already there is ignored by the source)
		void Listen()
		{
			if (auto pc = RE::PlayerCharacter::GetSingleton()) pc->AddAnimationGraphEventSink(&g_anim);
		}

		struct MenuSink : RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (e && !e->opening && e->menuName == RE::RaceSexMenu::MENU_NAME)
					Later(1000, [] { Listen(); g_glowElem = -1; Glow(); });
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_menu;

		struct EquipSink : RE::BSTEventSink<RE::TESEquipEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* e, RE::BSTEventSource<RE::TESEquipEvent>*) override
			{
				if (!e || !e->actor || !e->actor->IsPlayerRef()) return RE::BSEventNotifyControl::kContinue;
				auto f = RE::TESForm::LookupByID(e->baseObject);
				if (f && f->Is(RE::FormType::Weapon)) Later(500, [] { Listen(); FinishOnPlayer(true); Glow(); });
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_equip;

		// switching the view (POV key, stick click or wheel zoom) puts the weapon on the other body: glow there
		struct ViewSink : RE::BSTEventSink<RE::InputEvent*>
		{
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* evs, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!evs || g_glowElem < 0) return RE::BSEventNotifyControl::kContinue;
				auto ue = RE::UserEvents::GetSingleton();
				for (auto e = *evs; e; e = e->next) {
					auto b = e->AsButtonEvent();
					if (!b || !b->IsDown()) continue;
					const auto& n = b->QUserEvent();
					if (n == ue->togglePOV || n == ue->zoomIn || n == ue->zoomOut) {
						Later(600, [] { Glow(); });
						break;
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_view;
	}

	void Init()
	{
		if (!Cfg().visuals) { spdlog::info("[Visuals] Enable = 0: no weapon effects"); return; }
		FindLooks();
		if (auto h = RE::ScriptEventSourceHolder::GetSingleton()) h->AddEventSink<RE::TESEquipEvent>(&g_equip);
		if (auto im = RE::BSInputDeviceManager::GetSingleton()) im->AddEventSink(&g_view);
		if (auto ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menu);
	}

	void OnGameReady()
	{
		if (!g_ready) return;
		auto pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		Listen();  // the graph is new after a load
		g_glowElem = -1;
		Later(1500, [] { Glow(); });
	}

	void Refresh()
	{
		if (!g_ready) return;
		SKSE::GetTaskInterface()->AddTask([] { FinishOnPlayer(true); Glow(); });
	}
}
