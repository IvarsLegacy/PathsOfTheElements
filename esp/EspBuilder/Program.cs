// Pfade der Elemente - builds Pfade.esp (ESL) from scratch with Mutagen. Never edit the plugin by hand: change this file and rebuild.
// usage: EspBuilder <Skyrim Data folder (vanilla Skyrim.esm)> <project folder> <out folder>
//
// Local form IDs (the DLL uses them, native/src/Forms.h):
//   0x800 PF_TrainerQuest         start-game-enabled, owns the trainer dialogue
//   0x840 PF_TrainerBranch        top-level player branch, 0x841 topic "Lehre mich deinen Pfad.", 0x842 info (goodbye; DLL opens the tree on its end)
//   0x810-0x812 MGEF hit fire/frost/shock (copies of the vanilla weapon-enchantment hits + keyword PF_OwnHit), 0x820-0x822 their spells
//   0x813 MGEF Brand (fire damage over time), 0x823 spell 4 s, 0x824 spell 6 s
//   0x814 MGEF Kaelte (copy of FrostSlowFFContact), 0x825 spell 3 s
//   0x815 MGEF Starre (copy of the Ice Form effect), 0x826 spell 2 s
//   0x816-0x818 MGEF Schock: weakness to fire/frost/shock (copies of the poison effects), 0x827 spell 8 s with all three
//   0x819 MGEF + 0x828 lesser power "Pfade bedenken" (script archetype, no script: the DLL listens for the cast)
//   0x850 KYWD PF_OwnHit (our own hits: the element perks skip them, the DLL already scaled them)
//   0x870-0x875 ARTO effect art: hand glow fire/frost/shock, arrow trail fire/frost/shock (1.0.2)
//   0x901-0x909 perks: +10 % magnitude of fire (901-903) / frost (904-906) / shock (907-909) spells
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Skyrim;
using Noggog;

if (args.Length < 3) { Console.WriteLine("usage: EspBuilder <Skyrim Data> <project> <out>"); return 1; }
var dataDir = args[0];
var outDir = args[2];
Directory.CreateDirectory(outDir);
var report = new List<string>();

var key = ModKey.FromNameAndExtension("Pfade.esp");
var mod = new SkyrimMod(key, SkyrimRelease.SkyrimSE);
mod.ModHeader.Flags |= SkyrimModHeader.HeaderFlag.Small;
mod.ModHeader.Author = "Claude";
mod.ModHeader.Description = "Paths of the Elements - passive tree, trainers, elemental ailments (needs Pfade.dll)";
FormKey K(uint id) => new(key, id);
var sk = ModKey.FromNameAndExtension("Skyrim.esm");
FormKey S(uint id) => new(sk, id);

using var skyrim = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(dataDir, "Skyrim.esm"), SkyrimRelease.SkyrimSE);
IMagicEffectGetter V(uint id) => skyrim.MagicEffects.First(m => m.FormKey == S(id));

// ---------------------------------------------------------------- keyword
var own = new Keyword(K(0x850), SkyrimRelease.SkyrimSE) { EditorID = "PF_OwnHit" };
mod.Keywords.Add(own);

// ---------------------------------------------------------------- magic effects (copies of vanilla ones)
MagicEffect Copy(uint src, uint id, string ed, string name, bool keepDuration)
{
    var m = (MagicEffect)V(src).Duplicate(K(id));
    m.EditorID = ed;
    m.Name = name;
    m.Keywords ??= new ExtendedList<IFormLinkGetter<IKeywordGetter>>();
    m.Keywords.Add(own.ToLink());
    if (keepDuration) m.Flags &= ~MagicEffect.Flag.NoDuration;
    m.Flags &= ~MagicEffect.Flag.PowerAffectsMagnitude;  // the DLL sets the exact magnitude
    m.CastType = CastType.FireAndForget;
    m.TargetType = TargetType.Touch;
    m.MenuDisplayObject.Clear();
    mod.MagicEffects.Add(m);
    report.Add($"MGEF {id:X3} {ed} <- Skyrim.esm {src:X6} {V(src).EditorID}: archetype {m.Archetype.GetType().Name} av {m.Archetype.ActorValue} resist {m.ResistValue} flags {m.Flags} cast {m.CastType} target {m.TargetType}");
    return m;
}
Spell Sp(uint id, string ed, string name, params (MagicEffect e, float mag, int dur)[] effects)
{
    var first = effects[0].e;
    var s = new Spell(K(id), SkyrimRelease.SkyrimSE)
    {
        EditorID = ed, Name = name, Type = SpellType.Spell, CastType = first.CastType, TargetType = first.TargetType,
        EquipmentType = new FormLinkNullable<IEquipTypeGetter>(S(0x013F44)),  // EitherHand
        Flags = SpellDataFlag.ManualCostCalc | SpellDataFlag.NoAbsorbOrReflect, BaseCost = 0,
    };
    foreach (var (e, mag, dur) in effects)
        s.Effects.Add(new Effect { BaseEffect = e.ToNullableLink(), Data = new EffectData { Magnitude = mag, Duration = dur, Area = 0 } });
    mod.Spells.Add(s);
    return s;
}

var hitFire = Copy(0x04605A, 0x810, "PF_HitFire", "Fire Damage", false);
var hitFrost = Copy(0x04605B, 0x811, "PF_HitFrost", "Frost Damage", false);
var hitShock = Copy(0x04605C, 0x812, "PF_HitShock", "Shock Damage", false);
Sp(0x820, "PF_HitFireSpell", "Fire Damage", (hitFire, 1, 0));
Sp(0x821, "PF_HitFrostSpell", "Frost Damage", (hitFrost, 1, 0));
Sp(0x822, "PF_HitShockSpell", "Shock Damage", (hitShock, 1, 0));

var burn = Copy(0x04605A, 0x813, "PF_Burn", "Burning", true);
burn.Description = "Burns, taking health every second.";
Sp(0x823, "PF_BurnSpell", "Burning", (burn, 1, 4));
Sp(0x824, "PF_BurnSpellLong", "Burning", (burn, 1, 6));

var chill = Copy(0x0B72A0, 0x814, "PF_Chill", "Chilled", true);
chill.Description = "Slowed.";
Sp(0x825, "PF_ChillSpell", "Chilled", (chill, 10, 3));

var freeze = Copy(0x0A0366, 0x815, "PF_Freeze", "Frozen", true);
Sp(0x826, "PF_FreezeSpell", "Frozen", (freeze, 0, 2));

var wFire = Copy(0x073F2D, 0x816, "PF_ShockWeakFire", "Shocked", true);
var wFrost = Copy(0x073F2E, 0x817, "PF_ShockWeakFrost", "Shocked", true);
var wShock = Copy(0x073F2F, 0x818, "PF_ShockWeakShock", "Shocked", true);
foreach (var w in new[] { wFire, wFrost, wShock }) { w.Description = "Takes more elemental damage."; }
Sp(0x827, "PF_ShockSpell", "Shocked", (wFire, 10, 8), (wFrost, 10, 8), (wShock, 10, 8));

// ---------------------------------------------------------------- lesser power: look at the tree
var powerEffect = new MagicEffect(K(0x819), SkyrimRelease.SkyrimSE)
{
    EditorID = "PF_ViewTreeEffect", Name = "Contemplate the Paths",
    Archetype = new MagicEffectArchetype(MagicEffectArchetype.TypeEnum.Script),
    CastType = CastType.FireAndForget, TargetType = TargetType.Self,
    Flags = MagicEffect.Flag.NoDuration | MagicEffect.Flag.NoMagnitude | MagicEffect.Flag.NoArea | MagicEffect.Flag.Painless | MagicEffect.Flag.NoHitEvent,
    Description = "Shows your passive tree. You can only learn at a trainer.",
    Sounds = new ExtendedList<MagicEffectSound>(),
};
mod.MagicEffects.Add(powerEffect);
var power = new Spell(K(0x828), SkyrimRelease.SkyrimSE)
{
    EditorID = "PF_ViewTree", Name = "Contemplate the Paths", Type = SpellType.LesserPower, CastType = CastType.FireAndForget, TargetType = TargetType.Self,
    EquipmentType = new FormLinkNullable<IEquipTypeGetter>(S(0x025BEE)),  // Voice
    Flags = SpellDataFlag.ManualCostCalc, BaseCost = 0,
};
power.Effects.Add(new Effect { BaseEffect = powerEffect.ToNullableLink(), Data = new EffectData() });
mod.Spells.Add(power);

// ---------------------------------------------------------------- element perks (spells only; weapon damage is done by the DLL)
Condition HasKw(FormKey kw, float value)
{
    var d = new EPMagic_SpellHasKeywordConditionData { RunOnType = Condition.RunOnType.Subject };
    d.Keyword.Link.SetTo(kw);
    return new ConditionFloat { CompareOperator = CompareOperator.EqualTo, ComparisonValue = value, Data = d };
}
var elems = new[] { ("Fire", S(0x01CEAD)), ("Frost", S(0x01CEAE)), ("Shock", S(0x01CEAF)) };
for (int e = 0; e < 3; e++)
    for (int r = 0; r < 3; r++)
    {
        uint id = (uint)(0x901 + e * 3 + r);
        var perk = new Perk(K(id), SkyrimRelease.SkyrimSE) { EditorID = $"PF_{elems[e].Item1}Spell{r + 1}", Name = $"Paths: {elems[e].Item1} {r + 1}", Playable = false, Hidden = true, NumRanks = 1 };
        var fx = new PerkEntryPointModifyValue
        {
            EntryPoint = APerkEntryPointEffect.EntryType.ModSpellMagnitude, Modification = PerkEntryPointModifyValue.ModificationType.Multiply,
            Value = 1.10f, PerkConditionTabCount = 2, Rank = 0, Priority = 0,
        };
        var pc = new PerkCondition { RunOnTabIndex = 1 };
        pc.Conditions.Add(HasKw(elems[e].Item2, 1));
        pc.Conditions.Add(HasKw(own.FormKey, 0));
        fx.Conditions.Add(pc);
        perk.Effects.Add(fx);
        mod.Perks.Add(perk);
    }

// ---------------------------------------------------------------- trainer dialogue
var quest = new Quest(K(0x800), SkyrimRelease.SkyrimSE) { EditorID = "PF_TrainerQuest", Priority = 50, Flags = Quest.Flag.StartGameEnabled, Type = Quest.TypeEnum.None, Name = "Paths Trainer" };
mod.Quests.Add(quest);
var trainers = new uint[] { 0x013480, 0x01A696, 0x01A694, 0x01A6D5, 0x01CD91, 0x01413F, 0x014146, 0x0132AA, 0x01338E, 0x01C197, 0x013B79, 0x0135E9, 0x01A6B7 };  // ..., Falion (Morthal), Brina Merilis (Dawnstar) since 1.1
var branch = new DialogBranch(K(0x840), SkyrimRelease.SkyrimSE) { EditorID = "PF_TrainerBranch", Category = DialogBranch.CategoryType.Player, Flags = DialogBranch.Flag.TopLevel };
branch.Quest.SetTo(quest);
mod.DialogBranches.Add(branch);
var topic = new DialogTopic(K(0x841), SkyrimRelease.SkyrimSE)
{
    EditorID = "PF_TrainerTopic", Name = "Teach me your path.", Priority = 50,
    Category = DialogTopic.CategoryEnum.Topic, Subtype = DialogTopic.SubtypeEnum.Custom, SubtypeName = new RecordType("CUST"),
};
topic.Quest.SetTo(quest);
topic.Branch.SetTo(branch);
branch.StartingTopic.SetTo(topic);
mod.DialogTopics.Add(topic);
var info = new DialogResponses(K(0x842), SkyrimRelease.SkyrimSE) { Flags = new DialogResponseFlags { Flags = DialogResponses.Flag.Goodbye } };
info.Responses.Add(new DialogResponse { Text = "Very well. Show me how far you have come.", ResponseNumber = 1, Emotion = Emotion.Neutral, EmotionValue = 50 });
for (int i = 0; i < trainers.Length; i++)
{
    var d = new GetIsIDConditionData { RunOnType = Condition.RunOnType.Subject };
    d.Object.Link.SetTo(S(trainers[i]));
    var c = new ConditionFloat { CompareOperator = CompareOperator.EqualTo, ComparisonValue = 1, Data = d };
    if (i < trainers.Length - 1) c.Flags |= Condition.Flag.OR;
    info.Conditions.Add(c);
}
topic.Responses.Add(info);

// ---------------------------------------------------------------- 0x860 MCM page (MCM Helper: Data\MCM\Config\Pfade\config.json). Optional:
// without MCM Helper the script has no parent and does nothing. PF_MCM sends "Pfade_SettingsChanged" when the page closes.
var mcmQ = new Quest(K(0x860), SkyrimRelease.SkyrimSE) { EditorID = "PF_MCMQuest", Priority = 0, Flags = Quest.Flag.StartGameEnabled, Type = Quest.TypeEnum.None };
mcmQ.Aliases.Add(new QuestAlias { ID = 0, Name = "PlayerAlias", ForcedReference = new FormLinkNullable<IPlacedGetter>(S(0x000014)), Flags = QuestAlias.Flag.AllowReserved });
mcmQ.VirtualMachineAdapter = new QuestAdapter
{
    Scripts = { new ScriptEntry { Name = "PF_MCM" } },
    Aliases = { new QuestFragmentAlias { Property = new ScriptObjectProperty { Object = mcmQ.ToLink<ISkyrimMajorRecordGetter>(), Alias = 0 }, Scripts = { new ScriptEntry { Name = "SKI_PlayerLoadGameAlias" } } } },
};
mod.Quests.Add(mcmQ);

// ---------------------------------------------------------------- 0x870-0x875 effect art (1.0.2): own meshes from tools/make_fx.py
// hand glow on the drawn bow (0x870 fire, 0x871 frost, 0x872 shock) and arrow trail (0x873-0x875). The DLL applies them itself.
var fxNames = new[] { "Feuer", "Frost", "Blitz" };
for (int i = 0; i < 6; i++)
{
    var kind = i < 3 ? "Hand" : "Pfeil";
    var el = fxNames[i % 3];
    mod.ArtObjects.Add(new ArtObject(K((uint)(0x870 + i)), SkyrimRelease.SkyrimSE)
    {
        EditorID = $"PF_FX{kind}{el}",
        Model = new Model { File = $"Pfade\\FX\\PF_{kind}{el}.nif" },
        Type = ArtObject.TypeEnum.MagicHitEffect,
    });
}

// ---------------------------------------------------------------- write
// header 1.70, not Mutagen's default 1.71: Skyrim 1.5.97 and 1.6 before 1.6.1130 skip 1.71 plugins without Backported ESL Support
mod.ModHeader.Stats.Version = 1.7f;
var outPath = Path.Combine(outDir, "Pfade.esp");
mod.WriteToBinary(outPath, new Mutagen.Bethesda.Plugins.Binary.Parameters.BinaryWriteParameters { MastersListOrdering = new Mutagen.Bethesda.Plugins.Binary.Parameters.MastersListOrderingByLoadOrder(new[] { sk }) });
report.Add($"records: {mod.EnumerateMajorRecords().Count()}");
File.WriteAllLines(outPath + ".report.txt", report);
foreach (var l in report) Console.WriteLine(l);
return 0;
