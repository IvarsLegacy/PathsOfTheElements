// Pfade - the passive tree: data (tree.json), the player's class and learned nodes (SKSE co-save), learning rules.
// Points: one per level above 1 (works on running saves without anything to catch up). They are spent only at a trainer,
// who teaches the nodes of his own part of the tree for points and gold (user wish 25.12., like the teachers in Gothic).
#include "Plugin.h"

#include <deque>
#include <unordered_set>
#include <fstream>
#include <nlohmann/json.hpp>

namespace PF::Tree
{
	namespace
	{
		std::vector<Node>    g_nodes;
		std::vector<Trainer> g_trainers;
		std::vector<Class>   g_classes;
		std::unordered_map<std::string, std::size_t> g_index;

		// saved state
		std::string           g_class;
		std::set<std::string> g_learned;

		// cache of the summed fx, rebuilt when the learned set changes
		std::unordered_map<std::string, float> g_stats;
		bool g_statsDirty = true;

		// actor values the tree raises (life, stamina, armour, resistances ...). They go on the player as permanent modifiers;
		// what is applied is kept in the co-save, so learning, unlearning and loading only ever add the difference.
		struct AvStat { const char* key; RE::ActorValue av; float unit; };
		constexpr AvStat kAv[] = {
			{ "life", RE::ActorValue::kHealth, 1.0f },          { "stamina", RE::ActorValue::kStamina, 1.0f },
			{ "magicka", RE::ActorValue::kMagicka, 1.0f },      { "armor", RE::ActorValue::kDamageResist, 1.0f },
			{ "res_fire", RE::ActorValue::kResistFire, 1.0f },  { "res_frost", RE::ActorValue::kResistFrost, 1.0f },
			{ "res_shock", RE::ActorValue::kResistShock, 1.0f },{ "move", RE::ActorValue::kSpeedMult, 1.0f },
			{ "life_regen", RE::ActorValue::kHealRateMult, 1.0f }, { "stamina_regen", RE::ActorValue::kStaminaRateMult, 1.0f },
			{ "bow_speed", RE::ActorValue::kBowSpeedBonus, 0.01f },
			{ "carry", RE::ActorValue::kCarryWeight, 1.0f },
		};
		std::map<int, float> g_applied;  // ActorValue -> amount currently on the player from the tree

		void Refresh()
		{
			if (!g_statsDirty) return;
			g_stats.clear();
			for (auto& id : g_learned)
				if (auto n = FindNode(id))
					for (auto& [k, v] : n->fx) g_stats[k] += v;
			g_statsDirty = false;
		}
		float Raw(const char* key)
		{
			auto it = g_stats.find(key);
			return it == g_stats.end() ? 0.0f : it->second;
		}

		RE::FormID ParseForm(const std::string& s)  // "Skyrim.esm|0x013480"
		{
			auto bar = s.find('|');
			if (bar == std::string::npos) return 0;
			auto dh = RE::TESDataHandler::GetSingleton();
			const auto file = s.substr(0, bar);
			const auto local = static_cast<RE::FormID>(std::stoul(s.substr(bar + 1), nullptr, 16));
			auto f = dh ? dh->LookupForm(local, file) : nullptr;
			return f ? f->GetFormID() : 0;
		}
		RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
		RE::TESBoundObject* Gold() { return RE::TESForm::LookupByID<RE::TESBoundObject>(0xF); }
		int PlayerGold()
		{
			auto pc = PC();
			auto g = Gold();
			if (!pc || !g) return 0;
			auto inv = pc->GetInventoryCounts([g](RE::TESBoundObject& o) { return &o == g; });
			auto it = inv.find(g);
			return it == inv.end() ? 0 : it->second;
		}
		bool TakeGold(int n)
		{
			if (n <= 0) return true;
			if (PlayerGold() < n) return false;
			PC()->RemoveItem(Gold(), n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			return true;
		}
		void GiveGold(int n)
		{
			if (n > 0 && PC() && Gold()) PC()->AddObjectToContainer(Gold(), nullptr, n, nullptr);
		}
		const Class* FindClass(const std::string& id)
		{
			for (auto& c : g_classes)
				if (c.id == id) return &c;
			return nullptr;
		}
		std::string StartOf(const std::string& cls)
		{
			auto c = FindClass(cls);
			return c ? c->start : "";
		}
		// the reference of a trainer's NPC: found once by its base (trainers are unique, their references persistent)
		std::unordered_map<RE::FormID, RE::ActorHandle> g_trainerRef;
		RE::Actor* TrainerActor(const Trainer& t)
		{
			if (!t.npc) return nullptr;
			if (g_trainerRef.empty()) {
				std::unordered_set<RE::FormID> bases;
				for (auto& tr : g_trainers) if (tr.npc) bases.insert(tr.npc);
				const auto& [map, lock] = RE::TESForm::GetAllForms();
				RE::BSReadLockGuard guard(lock.get());
				if (map)
					for (auto& [id, f] : *map) {
						auto a = f ? f->As<RE::Actor>() : nullptr;
						auto b = a ? a->GetActorBase() : nullptr;
						if (b && bases.contains(b->GetFormID()) && !g_trainerRef.contains(b->GetFormID())) g_trainerRef[b->GetFormID()] = a->GetHandle();
					}
				spdlog::info("trainer references found: {} of {}", g_trainerRef.size(), bases.size());
				if (g_trainerRef.empty()) g_trainerRef[0] = {};  // searched, nothing found: do not search again
			}
			auto it = g_trainerRef.find(t.npc);
			return it == g_trainerRef.end() ? nullptr : it->second.get().get();
		}

		// all learned nodes still connected to the class start if `without` is taken away
		bool StaysConnected(const std::string& without)
		{
			const auto start = StartOf(g_class);
			if (start.empty() || without == start) return false;
			std::set<std::string> seen{ start };
			std::deque<std::string> q{ start };
			while (!q.empty()) {
				auto n = FindNode(q.front());
				q.pop_front();
				if (!n) continue;
				for (auto& l : n->links)
					if (l != without && g_learned.contains(l) && seen.insert(l).second) q.push_back(l);
			}
			return seen.size() == g_learned.size() - 1;
		}
	}

	bool LoadDataInner();
	bool LoadData()
	{
		// a broken tree.json (hand edit, half copied) must not take the game down: log it and stay off
		try {
			return LoadDataInner();
		} catch (const std::exception& e) {
			spdlog::error("tree.json could not be read ({}) - the tree stays empty", e.what());
			std::scoped_lock l(Lock());
			g_nodes.clear(); g_trainers.clear(); g_classes.clear(); g_index.clear();
			return false;
		}
	}

	bool LoadDataInner()
	{
		std::scoped_lock l(Lock());
		g_nodes.clear(); g_trainers.clear(); g_classes.clear(); g_index.clear();
		std::ifstream f(kTree, std::ios::binary);
		if (!f) { spdlog::error("tree.json missing ({})", kTree); return false; }
		auto j = nlohmann::json::parse(f, nullptr, false, true);
		if (!j.is_object()) { spdlog::error("tree.json is not valid JSON"); return false; }
		for (auto& t : j.value("trainers", nlohmann::json::array())) {
			Trainer tr;
			tr.id = t.value("id", "");
			tr.name = t.value("name", "");
			tr.place = t.value("place", "");
			tr.npc = ParseForm(t.value("npc", ""));
			for (auto& c : t.value("classes", nlohmann::json::array())) tr.classes.push_back(c.get<std::string>());
			if (!tr.npc) spdlog::warn("trainer {}: NPC {} not found", tr.id, t.value("npc", ""));
			g_trainers.push_back(std::move(tr));
		}
		for (auto& c : j.value("classes", nlohmann::json::array()))
			g_classes.push_back({ c.value("id", ""), c.value("name", ""), c.value("start", ""), c.value("desc", "") });
		for (auto& n : j.value("nodes", nlohmann::json::array())) {
			Node nd;
			nd.id = n.value("id", "");
			nd.type = n.value("type", "small");
			nd.name = n.value("name", "");
			nd.trainer = n.value("trainer", "");
			nd.desc = n.value("desc", "");
			nd.needs = n.value("requires", "");
			nd.icon = n.value("icon", "");
			nd.elem = n.value("elem", "");
			nd.x = n.value("x", 0.0f);
			nd.y = n.value("y", 0.0f);
			nd.minLevel = n.value("minLevel", 0);
			for (auto& lk : n.value("links", nlohmann::json::array())) nd.links.push_back(lk.get<std::string>());
			for (auto& [k, v] : n.value("fx", nlohmann::json::object()).items()) nd.fx[k] = v.get<float>();
			if (n.contains("perk")) nd.perk = static_cast<RE::FormID>(std::stoul(n["perk"].get<std::string>(), nullptr, 16));
			g_index[nd.id] = g_nodes.size();
			g_nodes.push_back(std::move(nd));
		}
		g_statsDirty = true;
		spdlog::info("tree.json: {} nodes, {} trainers, {} classes", g_nodes.size(), g_trainers.size(), g_classes.size());
		return !g_nodes.empty();
	}

	const std::vector<Node>&    Nodes() { return g_nodes; }
	const std::vector<Trainer>& Trainers() { return g_trainers; }
	const std::vector<Class>&   Classes() { return g_classes; }
	const Node* FindNode(const std::string& id)
	{
		auto it = g_index.find(id);
		return it == g_index.end() ? nullptr : &g_nodes[it->second];
	}
	const Trainer* FindTrainer(const std::string& id)
	{
		for (auto& t : g_trainers)
			if (t.id == id) return &t;
		return nullptr;
	}
	const Trainer* TrainerOfNpc(RE::FormID base)
	{
		for (auto& t : g_trainers)
			if (t.npc && t.npc == base) return &t;
		return nullptr;
	}

	std::string ClassId() { std::scoped_lock l(Lock()); return g_class; }
	bool Learned(const std::string& id) { std::scoped_lock l(Lock()); return g_learned.contains(id); }
	int EarnedPoints()
	{
		auto pc = PC();
		return pc ? std::max(0, static_cast<int>(pc->GetLevel()) - 1) : 0;
	}
	int FreePoints()
	{
		std::scoped_lock l(Lock());
		int spent = 0;
		for (auto& id : g_learned) {
			auto n = FindNode(id);
			if (n && n->type != "start") ++spent;
		}
		return EarnedPoints() - spent;
	}
	int Ring(const std::string& id)
	{
		const auto start = StartOf(g_class);
		if (start.empty()) return -1;
		std::unordered_map<std::string, int> dist{ { start, 0 } };
		std::deque<std::string> q{ start };
		while (!q.empty()) {
			auto cur = q.front();
			q.pop_front();
			if (cur == id) return dist[cur];
			if (auto n = FindNode(cur))
				for (auto& l : n->links)
					if (!dist.contains(l)) { dist[l] = dist[cur] + 1; q.push_back(l); }
		}
		return -1;
	}
	int GoldCost(const Node& n)
	{
		if (n.type == "start") return 0;
		if (n.type == "keystone") return static_cast<int>(Cfg().keystoneGold);
		const int ring = std::max(1, Ring(n.id));
		return static_cast<int>(Cfg().goldPerRing * ring * (n.type == "notable" ? 2 : 1));
	}
	bool CanReach(const std::string& id)
	{
		auto n = FindNode(id);
		if (!n) return false;
		for (auto& l : n->links)
			if (g_learned.contains(l)) return true;
		return false;
	}
	bool TrainerDead(const std::string& trainerId)
	{
		auto t = FindTrainer(trainerId);
		auto a = t ? TrainerActor(*t) : nullptr;
		return a && a->IsDead();
	}
	// who takes over a dead trainer's nodes: a living trainer of the player's class; if none of them lives, any living class trainer
	bool CanTeach(const Node& n, const std::string& trainerId)
	{
		if (n.trainer == trainerId) return true;
		if (trainerId.empty() || !TrainerDead(n.trainer)) return false;
		auto me = FindTrainer(trainerId);
		if (!me || me->classes.empty() || TrainerDead(trainerId)) return false;
		auto teachesMine = [](const Trainer& t) { return std::find(t.classes.begin(), t.classes.end(), g_class) != t.classes.end(); };
		if (teachesMine(*me)) return true;
		for (auto& t : g_trainers)
			if (teachesMine(t) && !TrainerDead(t.id)) return false;  // a trainer of the player's class still lives: he takes it over
		return true;
	}
	bool SoulcoreLoaded() { return PluginLoaded("Marvellite - Soulcore Nucleo.esp"); }

	std::string LearnError(const std::string& id, const std::string& trainer)
	{
		std::scoped_lock l(Lock());
		auto n = FindNode(id);
		if (!n) return "Unknown node.";
		if (g_class.empty()) return "Choose a class first.";
		if (g_learned.contains(id)) return "Already learned.";
		if (!CanTeach(*n, trainer)) {
			auto t = FindTrainer(n->trainer);
			if (t && TrainerDead(t->id)) return Msg("{0} is dead. A living trainer of your class teaches this now.", { t->name });
			return t ? Msg("{0} ({1}) teaches this.", { t->name, t->place }) : "Nobody teaches this.";
		}
		if (n->type == "start") return "Starting points come with the class.";
		if (!CanReach(id)) return "Not connected to your tree.";
		if (!n->needs.empty() && n->needs == "soulcore" && !SoulcoreLoaded()) return "Needs Marvellite Soulcore.";
		if (n->minLevel > 0 && PC() && PC()->GetLevel() < n->minLevel) return Msg("Requires level {0}.", { std::to_string(n->minLevel) });
		if (FreePoints() <= 0) return "No free path points.";
		if (PlayerGold() < GoldCost(*n)) return Msg("Not enough gold ({0}).", { std::to_string(GoldCost(*n)) });
		return "";
	}

	std::string Learn(const std::string& id, const std::string& trainer)
	{
		std::scoped_lock l(Lock());
		if (auto e = LearnError(id, trainer); !e.empty()) return e;
		auto n = FindNode(id);
		if (!TakeGold(GoldCost(*n))) return "Not enough gold.";
		g_learned.insert(id);
		g_statsDirty = true;
		ApplyPerks();
		spdlog::info("learned {} at {} (free points now {})", id, trainer, FreePoints());
		return "";
	}

	std::string Unlearn(const std::string& id, const std::string& trainer)
	{
		std::scoped_lock l(Lock());
		auto n = FindNode(id);
		if (!n || !g_learned.contains(id)) return "Not learned.";
		if (n->type == "start") return "You only lose the starting point by changing class.";
		if (!CanTeach(*n, trainer)) {
			auto t = FindTrainer(n->trainer);
			return t ? Msg("Only {0} can make you forget this.", { t->name }) : "Nobody here can do that.";
		}
		if (!StaysConnected(id)) return "Other nodes depend on it. Forget the outer ones first.";
		const int cost = GoldCost(*n) / 2;
		if (!TakeGold(cost)) return Msg("Not enough gold ({0}).", { std::to_string(cost) });
		g_learned.erase(id);
		g_statsDirty = true;
		ApplyPerks();
		spdlog::info("unlearned {} at {}", id, trainer);
		return "";
	}

	std::string ChooseClass(const std::string& cls, const std::string& trainer)
	{
		std::scoped_lock l(Lock());
		auto c = FindClass(cls);
		auto t = FindTrainer(trainer);
		if (!c || !t) return "Unknown.";
		if (std::find(t->classes.begin(), t->classes.end(), cls) == t->classes.end()) return Msg("{0} does not teach this class.", { t->name });
		if (g_class == cls) return "That is already your class.";
		if (!g_class.empty()) {
			const int cost = static_cast<int>(Cfg().classChangeGold);
			if (!TakeGold(cost)) return Msg("Changing class costs {0} gold.", { std::to_string(cost) });
		}
		g_class = cls;
		g_learned.clear();
		g_learned.insert(c->start);
		g_statsDirty = true;
		ApplyPerks();
		spdlog::info("class {} chosen at {}", cls, trainer);
		return "";
	}

	float Stat(const std::string& key)
	{
		std::scoped_lock l(Lock());
		Refresh();
		auto it = g_stats.find(key);
		if (it == g_stats.end()) {
			auto t = Cfg().testStats.find(key);
			return t == Cfg().testStats.end() ? 0.0f : t->second;
		}
		// flags (ks_*, chain_*) stay 0/1; numbers follow the balance scale
		if (key.starts_with("ks_") || key.starts_with("chain_")) return it->second;
		return it->second * Cfg().damageScale;
	}

	void ApplyPerks()
	{
		std::scoped_lock l(Lock());
		auto pc = PC();
		if (!pc) return;
		for (auto& n : g_nodes) {
			if (!n.perk) continue;
			auto perk = EspForm<RE::BGSPerk>(n.perk);
			if (!perk) continue;
			const bool want = g_learned.contains(n.id);
			if (want && !pc->HasPerk(perk)) pc->AddPerk(perk);
			else if (!want && pc->HasPerk(perk)) pc->RemovePerk(perk);
		}
		ApplyValues();
	}

	void ApplyValues()
	{
		std::scoped_lock l(Lock());
		auto pc = PC();
		if (!pc) return;
		Refresh();
		std::map<int, float> want;
		for (auto& a : kAv) want[static_cast<int>(a.av)] += Raw(a.key) * a.unit;
		const float all = Raw("res_all");
		for (auto av : { RE::ActorValue::kResistFire, RE::ActorValue::kResistFrost, RE::ActorValue::kResistShock }) want[static_cast<int>(av)] += all;
		for (auto& [av, value] : want) {
			const float delta = value - g_applied[av];
			if (std::abs(delta) < 0.0001f) continue;
			pc->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, static_cast<RE::ActorValue>(av), delta);
			g_applied[av] = value;
			spdlog::info("actor value {}: {:+.2f} (now {:.2f} from the tree)", av, delta, value);
		}
	}

	// ---------------------------------------------------------------- co-save record 'TREE' v2: class, learned ids, applied actor values
	namespace
	{
		void WriteStr(SKSE::SerializationInterface* s, const std::string& v)
		{
			const auto n = static_cast<std::uint32_t>(v.size());
			s->WriteRecordData(n);
			if (n) s->WriteRecordData(v.data(), n);
		}
		bool ReadStr(SKSE::SerializationInterface* s, std::string& v)
		{
			std::uint32_t n = 0;
			if (!s->ReadRecordData(n) || n > 4096) return false;
			v.resize(n);
			return n == 0 || s->ReadRecordData(v.data(), n) == n;
		}
	}
	void OnSave(SKSE::SerializationInterface* s)
	{
		std::scoped_lock l(Lock());
		if (!s->OpenRecord('TREE', 2)) return;
		WriteStr(s, g_class);
		s->WriteRecordData(static_cast<std::uint32_t>(g_learned.size()));
		for (auto& id : g_learned) WriteStr(s, id);
		s->WriteRecordData(static_cast<std::uint32_t>(g_applied.size()));
		for (auto& [av, v] : g_applied) {
			s->WriteRecordData(static_cast<std::int32_t>(av));
			s->WriteRecordData(v);
		}
	}
	void OnLoad(SKSE::SerializationInterface* s, std::uint32_t version, std::uint32_t)
	{
		std::scoped_lock l(Lock());
		if (version != 1 && version != 2) return;
		g_class.clear();
		g_learned.clear();
		g_applied.clear();
		std::uint32_t count = 0;
		if (!ReadStr(s, g_class) || !s->ReadRecordData(count)) return;
		for (std::uint32_t i = 0; i < count && i < 1000; ++i) {
			std::string id;
			if (!ReadStr(s, id)) break;
			if (FindNode(id)) g_learned.insert(id);  // nodes removed from tree.json are dropped (their point comes back)
			else spdlog::warn("saved node {} is no longer in tree.json - dropped", id);
		}
		std::uint32_t avCount = 0;
		if (version >= 2 && s->ReadRecordData(avCount))
			for (std::uint32_t i = 0; i < avCount && i < 200; ++i) {
				std::int32_t av = 0;
				float v = 0;
				if (!s->ReadRecordData(av) || !s->ReadRecordData(v)) break;
				g_applied[av] = v;  // already on the player in this save; ApplyValues adds only what changed since
			}
		g_statsDirty = true;
		spdlog::info("loaded: class {}, {} nodes", g_class.empty() ? "-" : g_class, g_learned.size());
	}
	void OnRevert()
	{
		std::scoped_lock l(Lock());
		g_trainerRef.clear();  // looked up again after the next load
		g_class.clear();
		g_learned.clear();
		g_applied.clear();
		g_statsDirty = true;
	}
}
