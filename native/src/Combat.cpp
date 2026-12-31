// Pfade - damage rules and elemental ailments (player only).
//
// Weapon and arrow hits: a call hook in the game's hit processing hands us the finished HitData before the damage is
// applied (the same place Valhalla Combat and others use: ID 37673 / 38627, call at +0x3C0 / +0x4A8). There we
//   1. scale the damage with the tree's "increased" bonuses, Kernschuss, Zersplittern and Schock,
//   2. move the converted share out of the physical damage and cast it as fire / frost / shock (own spells, exact magnitude),
//   3. start the ailments of those elements.
// Spell hits (vanilla, mods, Soulcore bolts and blades): TESHitEvent -> ailments from the spell's own damage.
// Nothing runs on a timer: build-ups decay by the time since the last hit, worked out at the next hit.
#include "Plugin.h"

#include <chrono>

namespace PF::Combat
{
	namespace
	{
		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}

		struct Target
		{
			float  freeze = 0;          // 0..100
			double freezeLast = 0, freezeImmuneUntil = 0, frozenUntil = 0;
			float  shockPct = 0;
			double shockUntil = 0;
			float  burnDps = 0;
			double burnUntil = 0, chillUntil = 0;
			int    eqElem = -1;
			double eqUntil = 0;
			double exposedUntil[3] = { 0, 0, 0 };  // 1.1 Falion: Exposure per element
		};
		std::unordered_map<RE::FormID, Target> g_targets;
		double g_overloadUntil = 0;
		std::mutex g_mx;  // the table (hit hook and events run on the main thread, but be safe)

		enum class Cat { None, Bow, TwoHand, OneHand };
		Cat CategoryOf(const RE::TESObjectWEAP* w)
		{
			if (!w) return Cat::None;
			if (w->IsBow() || w->IsCrossbow()) return Cat::Bow;
			if (w->IsTwoHandedSword() || w->IsTwoHandedAxe()) return Cat::TwoHand;
			if (w->IsOneHandedSword() || w->IsOneHandedDagger() || w->IsOneHandedAxe() || w->IsOneHandedMace()) return Cat::OneHand;
			return Cat::None;
		}
		const char* kElemName[3] = { "fire", "frost", "shock" };
		float MaxHealth(RE::Actor* a)
		{
			const float v = a->AsActorValueOwner()->GetPermanentActorValue(RE::ActorValue::kHealth);
			return v > 1.0f ? v : 1.0f;
		}
		bool NeverFreezes(RE::Actor* a) { return a->HasKeywordString("ActorTypeDragon") || a->HasKeywordString("ActorTypeGiant"); }
		bool IsBoss(RE::Actor* a)
		{
			auto base = a->GetActorBase();
			return base && base->IsUnique();
		}

		// ------------------------------------------------------------ casting (next frame, through the task queue)
		void CastOn(RE::ActorHandle target, RE::FormID local, float magnitude)
		{
			SKSE::GetTaskInterface()->AddTask([target, local, magnitude] {
				auto t = target.get();
				auto pc = RE::PlayerCharacter::GetSingleton();
				auto spell = EspForm<RE::SpellItem>(local);
				if (!t || !pc || !spell || t->IsDead()) return;
				if (auto caster = pc->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant))
					caster->CastSpellImmediate(spell, false, t.get(), 1.0f, false, magnitude, pc);
			});
		}
		// "gain N life / stamina per enemy hit": at most one gain per 0.25 s (a cleave or a split arrow does not multiply it)
		void OnHitGains()
		{
			static double last = 0;
			const double now = Now();
			if (now - last < 0.25) return;
			const float life = Tree::Stat("life_on_hit"), stam = Tree::Stat("stamina_on_hit");
			if (life <= 0 && stam <= 0) return;
			last = now;
			SKSE::GetTaskInterface()->AddTask([life, stam] {
				auto pc = RE::PlayerCharacter::GetSingleton();
				if (!pc || pc->IsDead()) return;
				if (life > 0) pc->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, life);
				if (stam > 0) pc->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kStamina, stam);
			});
		}
		RE::FormID HitSpellOf(int e) { return e == 0 ? Id::HitFire : (e == 1 ? Id::HitFrost : Id::HitShock); }
		const char* kExposeKey[3] = { "expose_fire", "expose_frost", "expose_shock" };
		bool AnyExposed(const Target& t, double now) { return now < t.exposedUntil[0] || now < t.exposedUntil[1] || now < t.exposedUntil[2]; }
		// Exposure: the first hit of an element marks the target for 6 s; while it lasts, that element hits 20% harder
		// (the resistance cut, worked out on our own damage). Returns the factor for this hit (call with g_mx held).
		float Expose(Target& t, int e, double now)
		{
			if (Tree::Stat(kExposeKey[e]) <= 0) return 1.0f;
			if (now < t.exposedUntil[e]) return 1.0f + 0.2f * (1.0f + Tree::Stat("expose_eff") / 100.0f);
			t.exposedUntil[e] = now + 6.0;
			static int logged = 0;
			if (logged < 10) { ++logged; spdlog::info("exposed to {}", kElemName[e]); }
			return 1.0f;
		}

		// ------------------------------------------------------------ ailments
		void Ailment(RE::Actor* victim, int e, float dmg, bool power)
		{
			if (!victim || dmg <= 0.0f || victim->IsDead()) return;
			const auto& c = Cfg();
			if (e != 0 && Tree::Stat("ks_avatar") > 0) return;  // Feueravatar: no chill, freeze or shock
			const double now = Now();
			std::scoped_lock l(g_mx);
			auto& t = g_targets[victim->GetFormID()];
			// "increased effect of ailments", plus "stronger on exposed enemies" (1.1 Falion)
			const float eff = 1.0f + (Tree::Stat("ailment_eff") + (AnyExposed(t, now) ? Tree::Stat("ailment_dur_exposed") : 0.0f)) / 100.0f;
			const float share = dmg / MaxHealth(victim) * eff;
			const auto h = victim->GetHandle();
			if (e == 0) {
				if (dmg < c.burnMin) return;
				const float dps = dmg * c.burnShare * eff;
				const bool longer = Tree::Stat("burn_duration") > 0;
				if (now < t.burnUntil && dps <= t.burnDps) return;  // a stronger burn replaces a weaker one, no stacks
				t.burnDps = dps;
				t.burnUntil = now + (longer ? 6.0 : 4.0);
				CastOn(h, longer ? Id::BurnLong : Id::Burn, dps);
			} else if (e == 1) {
				const float slow = std::min(share * c.chillFactor, c.chillMax);
				if (slow >= c.chillMin) { CastOn(h, Id::Chill, slow); t.chillUntil = now + 3.0; }
				if (NeverFreezes(victim) || now < t.freezeImmuneUntil) return;
				t.freeze = std::max(0.0f, t.freeze - c.freezeDecay * static_cast<float>(now - t.freezeLast));
				float add = share * c.freezeFactor * (1.0f + Tree::Stat("freeze_build") / 100.0f);
				if (power) add *= 1.0f + Tree::Stat("power_ailment") / 100.0f;
				if (IsBoss(victim)) add *= c.freezeBossMult;
				t.freeze += add;
				t.freezeLast = now;
				if (t.freeze >= 100.0f) {
					t.freeze = 0;
					t.frozenUntil = now + 2.5;
					t.freezeImmuneUntil = now + 2.0 + c.freezeImmune;
					CastOn(h, Id::Freeze, 0.0f);
					spdlog::info("frozen: {:08X}", victim->GetFormID());
				}
			} else {
				const float raw = share * c.shockFactor;
				if (raw < c.shockMin) return;
				const float cap = std::max(c.shockMax, Tree::Stat("shock_max"));
				const float pct = std::min(raw, cap);
				if (now < t.shockUntil && pct <= t.shockPct) return;
				t.shockPct = pct;
				t.shockUntil = now + c.shockSeconds;
				CastOn(h, Id::Shock, pct);
			}
		}

		// a hit jumps to the nearest other hostile actor
		void Chain(RE::Actor* from, int e, float amount)
		{
			auto pc = RE::PlayerCharacter::GetSingleton();
			auto tes = RE::TES::GetSingleton();
			if (!from || !pc || !tes || amount < 1.0f) return;
			RE::Actor* best = nullptr;
			float bestD = Cfg().chainRadius;
			tes->ForEachReferenceInRange(from, Cfg().chainRadius, [&](RE::TESObjectREFR* r) {
				auto a = r ? r->As<RE::Actor>() : nullptr;
				if (a && a != from && a != pc && !a->IsDead() && a->IsHostileToActor(pc)) {
					const float d = a->GetPosition().GetDistance(from->GetPosition());
					if (d < bestD) { bestD = d; best = a; }
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			if (!best) return;
			CastOn(best->GetHandle(), HitSpellOf(e), amount);
			Ailment(best, e, amount, false);
		}

		// Forked Flight (1.1): an elemental arrow hit also strikes the two nearest other hostile actors within 8 m
		void Fork(RE::Actor* from, const float* amount)
		{
			auto pc = RE::PlayerCharacter::GetSingleton();
			auto tes = RE::TES::GetSingleton();
			if (!from || !pc || !tes) return;
			std::vector<std::pair<float, RE::Actor*>> around;
			tes->ForEachReferenceInRange(from, 560.0f, [&](RE::TESObjectREFR* r) {
				auto a = r ? r->As<RE::Actor>() : nullptr;
				if (a && a != from && a != pc && !a->IsDead() && a->IsHostileToActor(pc)) around.emplace_back(a->GetPosition().GetDistance(from->GetPosition()), a);
				return RE::BSContainer::ForEachResult::kContinue;
			});
			std::sort(around.begin(), around.end(), [](auto& x, auto& y) { return x.first < y.first; });
			static int logged = 0;
			if (logged < 10 && !around.empty()) { ++logged; spdlog::info("Forked Flight: {} more target(s)", std::min<std::size_t>(around.size(), 2)); }
			for (std::size_t i = 0; i < around.size() && i < 2; ++i)
				for (int e = 0; e < 3; ++e)
					if (amount[e] >= 1.0f) {
						CastOn(around[i].second->GetHandle(), HitSpellOf(e), amount[e] * 0.5f);
						Ailment(around[i].second, e, amount[e] * 0.5f, false);
					}
		}

		// Shield Wall (1.1 Brina): "increased block effectiveness" - a blocked hit on the player lets less through
		void PlayerBlock(RE::Actor* victim, RE::HitData& hit)
		{
			if (!victim || !victim->IsPlayerRef() || !hit.flags.any(RE::HitData::Flag::kBlocked)) return;
			const float inc = Tree::Stat("block_inc");
			const float old = hit.percentBlocked;
			if (inc <= 0 || old <= 0.0f || old >= 1.0f) return;
			const float now = std::min(1.0f, old * (1.0f + inc / 100.0f));
			hit.totalDamage *= (1.0f - now) / (1.0f - old);
			static int logged = 0;
			if (logged < 10) { ++logged; spdlog::info("Shield Wall: blocked {:.0f}% -> {:.0f}%", old * 100.0f, now * 100.0f); }
		}

		// ------------------------------------------------------------ the weapon hit
		void Process(RE::Actor* victim, RE::HitData& hit)
		{
			PlayerBlock(victim, hit);
			auto agg = hit.aggressor.get();
			if (!agg || !agg->IsPlayerRef() || !victim || victim->IsDead() || hit.totalDamage <= 0.0f) return;
			const Cat cat = CategoryOf(hit.weapon);
			if (cat == Cat::None) return;
			const double now = Now();
			// The game can hand the same arrow hit through this call twice in one frame (seen in the main game,
			// 25.12.: two identical log lines per arrow). The second pass gets the same physical share and nothing else,
			// so conversion, casts and ailments happen once per hit.
			static std::uint32_t lastVictim = 0, lastSource = 0;
			static float lastIn = -1.0f, lastOut = 0.0f;
			static double lastAt = -1.0;
			{
				const std::uint32_t src = hit.sourceRef.native_handle();
				if (victim->GetFormID() == lastVictim && src == lastSource && hit.totalDamage == lastIn && now - lastAt < 0.1) {
					static int dupLogged = 0;
					if (dupLogged < 10) { ++dupLogged; spdlog::info("hit {:08X}: same hit came a second time (another archery mod?) - physical {:.1f} only, no second conversion", victim->GetFormID(), lastOut); }
					hit.totalDamage = lastOut;
					return;
				}
				lastVictim = victim->GetFormID();
				lastSource = src;
				lastIn = hit.totalDamage;
				lastAt = now;
				lastOut = hit.totalDamage;  // set to the final physical share further down
			}
			const bool power = hit.flags.any(RE::HitData::Flag::kPowerAttack);

			// 1. increased damage (added up), then the "more" multipliers
			float inc = 0;
			if (cat == Cat::Bow) inc = Tree::Stat("bow_inc");
			else inc = Tree::Stat("melee_inc") + Tree::Stat(cat == Cat::TwoHand ? "melee2h_inc" : "melee1h_inc");
			if (power && cat != Cat::Bow) inc += Tree::Stat("power_inc");
			if (hit.flags.any(RE::HitData::Flag::kSneakAttack)) inc += Tree::Stat("sneak_inc");
			if (hit.flags.any(RE::HitData::Flag::kCritical) && Tree::Stat("ks_overload") <= 0) inc += Tree::Stat("crit_inc");  // 1.1: Overload takes crit damage boni away
			{
				std::scoped_lock l(g_mx);  // "increased damage against burning / chilled / shocked enemies"
				if (auto it = g_targets.find(victim->GetFormID()); it != g_targets.end()) {
					if (now < it->second.burnUntil) inc += Tree::Stat("inc_vs_burning");
					if (now < it->second.chillUntil || now < it->second.frozenUntil) inc += Tree::Stat("inc_vs_chilled");
					if (now < it->second.shockUntil) inc += Tree::Stat("inc_vs_shocked");
				}
			}
			float mult = 1.0f + inc / 100.0f;
			if (cat == Cat::Bow && Tree::Stat("ks_pointblank") > 0) {
				const float d = agg->GetPosition().GetDistance(victim->GetPosition());  // 70 units ~ 1 m
				mult *= 1.3f - 0.5f * std::clamp((d - 700.0f) / 1400.0f, 0.0f, 1.0f);
			}
			float shockMult = 1.0f;
			{
				std::scoped_lock l(g_mx);
				if (auto it = g_targets.find(victim->GetFormID()); it != g_targets.end()) {
					auto& t = it->second;
					if (now < t.frozenUntil && Tree::Stat("shatter") > 0) { mult *= 1.0f + Tree::Stat("shatter") / 100.0f; t.frozenUntil = 0; }
					if (now < t.shockUntil) shockMult = 1.0f + t.shockPct / 100.0f;  // elements get it through the weakness spell
				}
			}
			if (hit.flags.any(RE::HitData::Flag::kCritical) && Tree::Stat("ks_overload") > 0) g_overloadUntil = now + 8.0;
			float dmg = hit.totalDamage * mult;

			// 2. conversion physical -> shock / frost / fire (at most 100 %)
			const char* pre = cat == Cat::Bow ? "conv_bow_" : "conv_melee_";
			float conv[3] = { Tree::Stat(std::string(pre) + "fire"), Tree::Stat(std::string(pre) + "frost"), Tree::Stat(std::string(pre) + "shock") };
			const float total = conv[0] + conv[1] + conv[2];
			if (total > 100.0f) for (auto& v : conv) v *= 100.0f / total;
			float elem[3] = { dmg * conv[0] / 100.0f, dmg * conv[1] / 100.0f, dmg * conv[2] / 100.0f };
			const float phys = dmg - elem[0] - elem[1] - elem[2];
			if (cat != Cat::Bow) {  // Elementare Schneide: extra as the element the weapon converts to most
				const float extra = Tree::Stat("extra_as_conv");
				int best = conv[0] >= conv[1] && conv[0] >= conv[2] ? 0 : (conv[1] >= conv[2] ? 1 : 2);
				if (extra > 0 && conv[best] > 0) elem[best] += dmg * extra / 100.0f;
			}
			if (Tree::Stat("ks_avatar") > 0) {  // Feueravatar: half of shock and frost becomes fire
				elem[0] += 0.5f * (elem[1] + elem[2]);
				elem[1] *= 0.5f;
				elem[2] *= 0.5f;
			}
			{
				static int logged = 0;  // the first hits of a session go to Pfade.log, so a test can see the hook work
				if (logged < 25) {
					++logged;
					spdlog::info("hit {:08X}: {} {:.1f} -> x{:.2f} = {:.1f} (phys {:.1f}, fire {:.1f}, frost {:.1f}, shock {:.1f})", victim->GetFormID(),
						cat == Cat::Bow ? "bow" : (cat == Cat::TwoHand ? "2h" : "1h"), hit.totalDamage, mult, dmg, phys * shockMult, elem[0], elem[1], elem[2]);
				}
			}
			hit.totalDamage = std::max(0.0f, phys * shockMult);
			lastOut = hit.totalDamage;
			OnHitGains();

			// 3. elemental parts: their own "increased", Ueberladung, Gleichgewicht, then cast and ailments
			const float elemInc = Tree::Stat("elem_inc");
			const char* incKey[3] = { "fire_inc", "frost_inc", "shock_inc" };
			const bool overload = now < g_overloadUntil;
			float dealt[3] = { 0, 0, 0 };
			for (int e = 0; e < 3; ++e) {
				if (elem[e] < 0.5f) continue;
				float amount = elem[e] * (1.0f + (elemInc + Tree::Stat(incKey[e])) / 100.0f);
				if (overload) amount *= 1.4f;
				{
					std::scoped_lock l(g_mx);
					auto& t = g_targets[victim->GetFormID()];
					amount *= Expose(t, e, now);
					if (Tree::Stat("ks_equilibrium") > 0) {
						if (now < t.eqUntil) amount *= (t.eqElem == e) ? 0.75f : 1.25f;
						t.eqElem = e;
						t.eqUntil = now + 5.0;
					}
				}
				dealt[e] = amount;
				CastOn(victim->GetHandle(), HitSpellOf(e), amount);
				Ailment(victim, e, amount, power);
				if ((e == 2 && Tree::Stat("chain_shock") > 0) || (cat == Cat::Bow && Tree::Stat("chain_bow") > 0)) Chain(victim, e, amount * Cfg().chainShare);
			}
			if (cat == Cat::Bow && Tree::Stat("fork_bow") > 0) Fork(victim, dealt);  // once per arrow: the fork hits are spells, not arrows
		}

		struct HitHook
		{
			static void thunk(RE::Actor* victim, RE::HitData& hit)
			{
				Process(victim, hit);
				func(victim, hit);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// ------------------------------------------------------------ spell hits and deaths
		struct HitSink : RE::BSTEventSink<RE::TESHitEvent>
		{
			RE::FormID lastTarget = 0, lastSource = 0;
			double     lastTime = 0;
			RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* e, RE::BSTEventSource<RE::TESHitEvent>*) override
			{
				if (!e || !e->cause || !e->cause->IsPlayerRef() || !e->target) return RE::BSEventNotifyControl::kContinue;
				auto victim = e->target->As<RE::Actor>();
				auto spell = RE::TESForm::LookupByID<RE::MagicItem>(e->source);
				if (!victim || !spell || victim->IsDead()) return RE::BSEventNotifyControl::kContinue;
				if (auto f = spell->GetFile(0); f && std::string_view(f->GetFilename()) == kEsp) return RE::BSEventNotifyControl::kContinue;  // ours
				const double now = Now();
				if (victim->GetFormID() == lastTarget && e->source == lastSource && now - lastTime < 0.15) return RE::BSEventNotifyControl::kContinue;
				lastTarget = victim->GetFormID(); lastSource = e->source; lastTime = now;
				float dmg[3] = { 0, 0, 0 };
				for (auto eff : spell->effects) {
					auto mg = eff ? eff->baseEffect : nullptr;
					if (!mg || mg->GetArchetype() != RE::EffectSetting::Archetype::kValueModifier || mg->data.primaryAV != RE::ActorValue::kHealth) continue;
					const int el = mg->HasKeywordString("MagicDamageFire") ? 0 : (mg->HasKeywordString("MagicDamageFrost") ? 1 : (mg->HasKeywordString("MagicDamageShock") ? 2 : -1));
					if (el >= 0) dmg[el] += eff->effectItem.magnitude;
				}
				// Kernresonanz: a Soulcore weapon in hand adds a share of the spell as an extra hit
				const float sc = Tree::Stat("soulcore_power");
				bool soulcore = false;
				if (sc > 0) {
					auto pc = RE::PlayerCharacter::GetSingleton();
					for (bool left : { false, true })
						if (auto w = pc->GetEquippedObject(left); w && w->GetFile(0) && std::string_view(w->GetFile(0)->GetFilename()).find("Soulcore") != std::string_view::npos) soulcore = true;
				}
				for (int el = 0; el < 3; ++el) {
					if (dmg[el] <= 0) continue;
					{
						std::scoped_lock l(g_mx);  // spells expose too (their own damage stays as the game makes it)
						Expose(g_targets[victim->GetFormID()], el, now);
					}
					if (soulcore) CastOn(victim->GetHandle(), HitSpellOf(el), dmg[el] * sc / 100.0f);
					Ailment(victim, el, dmg[el], false);
					if (el == 2 && Tree::Stat("chain_shock") > 0) Chain(victim, el, dmg[el] * Cfg().chainShare);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_hit;

		struct DeathSink : RE::BSTEventSink<RE::TESDeathEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* e, RE::BSTEventSource<RE::TESDeathEvent>*) override
			{
				if (!e || !e->dead || !e->actorDying) return RE::BSEventNotifyControl::kContinue;
				auto dying = e->actorDying->As<RE::Actor>();
				if (!dying) return RE::BSEventNotifyControl::kContinue;
				bool burning = false;
				{
					std::scoped_lock l(g_mx);
					if (auto it = g_targets.find(dying->GetFormID()); it != g_targets.end()) {
						burning = Now() < it->second.burnUntil;
						g_targets.erase(it);
					}
				}
				const float pct = Tree::Stat("burn_explode");
				if (!burning || pct <= 0) return RE::BSEventNotifyControl::kContinue;
				// Feuersbrunst: the burning corpse explodes on hostile actors within 4 m
				auto pc = RE::PlayerCharacter::GetSingleton();
				const float amount = MaxHealth(dying) * pct / 100.0f;
				if (auto tes = RE::TES::GetSingleton())
					tes->ForEachReferenceInRange(dying, 280.0f, [&](RE::TESObjectREFR* r) {
						auto a = r ? r->As<RE::Actor>() : nullptr;
						if (a && a != dying && a != pc && !a->IsDead() && a->IsHostileToActor(pc)) CastOn(a->GetHandle(), Id::HitFire, amount);
						return RE::BSContainer::ForEachResult::kContinue;
					});
				spdlog::info("Feuersbrunst: {:08X} exploded ({:.0f} fire)", dying->GetFormID(), amount);
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_death;
	}

	void Install()
	{
		if (!Cfg().hitHook) { spdlog::info("[Combat] HitHook = 0: no conversion and no weapon bonuses"); return; }
		REL::Relocation<std::uintptr_t> site{ RELOCATION_ID(37673, 38627), REL::VariantOffset(0x3C0, 0x4A8, 0x0) };
		const auto addr = site.address();
		// the hook writes a call over a call: if the byte there is not a call, this game build differs - stay off
		if (*reinterpret_cast<const std::uint8_t*>(addr) != 0xE8) {
			spdlog::error("hit hook: no call at {:X} (byte {:02X}) - conversion and weapon bonuses stay off", addr, *reinterpret_cast<const std::uint8_t*>(addr));
			return;
		}
		SKSE::AllocTrampoline(32);
		HitHook::func = SKSE::GetTrampoline().write_call<5>(addr, HitHook::thunk);
		spdlog::info("hit hook installed at {:X}", addr);
	}

	void RegisterEvents()
	{
		if (auto h = RE::ScriptEventSourceHolder::GetSingleton()) {
			h->AddEventSink<RE::TESHitEvent>(&g_hit);
			h->AddEventSink<RE::TESDeathEvent>(&g_death);
		}
	}

	void Reset()
	{
		std::scoped_lock l(g_mx);
		g_targets.clear();
		g_overloadUntil = 0;
	}
}
