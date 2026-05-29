
import re

mutations = [
    ("MUT_PLUS_INT", "Genius", "You grow a giant, pulsing brain.", "Your brain returns to normal size."),
    ("MUT_PLUS_STR", "Bulging muscle", "You grow thick, ropey muscles.", "Your muscles return to normal size."),
    ("MUT_PLUS_CON", "Double heart", "You grow a second heart in your chest.", "Your second heart shrivels away."),
    ("MUT_PLUS_WIS", "Mystical awareness", "You are aware of other dimensions.", "You lose awareness of other dimensions."),
    ("MUT_PLUS_CHR", "Hypnotic gaze", "Your gaze is hypnotic.", "Your gaze is not nypnotic anymore."),
    ("MUT_PLUS_DEX", "Expanded nervous system", "Your reactions are now much quicker.", "Your reactions are not as quick as they used to be..."),
    ("MUT_CENTAUR_BODY", "Centaur Body", "Your torso merges with a powerful equine frame (+3 Speed, 2-tile bulk).", "Your equine lower body shrivels away."),
    ("MUT_PLUS_STEALTH", "Sound distortion", "You now move more stealthily.", "You don't move as stealthily as you used to."),
    ("MUT_PLUS_AC", "Distortion field", "You are protected.", "Your distortion field disappears."),
    ("MUT_ESP", "Telepathy", "You sense intelligent life.", "You lose telepathy."),
    ("MUT_GLOW", "Lunimescence", "Your skin starts to glow.", "Your skin stops glowing."),
    ("MUT_PHASE_WALKER", "Phase-Walker", "Your body shimmers as you slip between dimensions (No scrolls, ring flicker).", "Your physical form feels solid and anchored again."),
    ("MUT_FLYING", "Wings", "You grow small wings.", "Your wings shrivel away."),
    ("MUT_VAMPIRIC", "Life leech", "You gain vampiric abilities.", "You lose your life-leeching abilities."),
    ("MUT_WEIRD_ATTACKS", "Chaos funnel", "You start channeling wild magic.", "You stop channeling wild magic."),
    ("MUT_SUPERIOR_OCULARS", "Superior Oculars", "Your eyes multiply and bulge, granting total awareness (Photophobia, sensory overload).", "Your vision narrows to a standard perspective."),
    ("MUT_IMM_FIRE", "Fiery essence", "You are immune to fire.", "You lose your fiery essence."),
    ("MUT_IMM_ELEC", "Electrical essence", "You are immune to electricity.", "You lose your electrical essence."),
    ("MUT_IMM_ACID", "Corrosive essence", "You are immune to acids.", "You lose your corrosive essence."),
    ("MUT_IMM_COLD", "Frigid essence", "You are immune to cold.", "You lose your frigid essence."),
    ("MUT_SEE_INVIS", "See invisible", "You start sensing invisible creatures.", "You stop sensing invisible creatures."),
    ("MUT_FREE_ACT", "Quicksilver", "You are immune to paralysis.", "You are not immune to paralysis."),
    ("MUT_SLOW_DIGEST", "Metabolic balance", "You start controlling you metabolism better.", "You can't control your metabolism as well as you used to..."),
    ("MUT_REGENERATE", "Regeneration", "You start regenerating.", "You stop regenerating."),
    ("MUT_HOLLOW_BONES", "Hollow Bones", "Your bones become porous and incredibly light (+4 Speed, fragile).", "Your bones feel dense and heavy once more."),
    ("MUT_HOLD_LIFE", "Anti-life leech", "You are protected against leeching attacks.", "You lose your protection against leeching attacks."),
    ("MUT_RES_BLIND", "Echolocation", "You can sense your surroundings without light.", "You lose your echolocation abilities."),
    ("MUT_RES_FEAR", "Fearless", "You are fearless.", "You stop being fearless."),
    ("MUT_RES_CONF", "Clear-mindedness", "You are protected against confusion.", "You lose protection against confusion."),
    ("MUT_RES_POIS", "Heightened immunity", "You are protected against poisons.", "You lose protection against poisons."),
    ("MUT_RES_ACID", "Resist acid", "You resist acid.", "You stop resisting acid."),
    ("MUT_RES_ELEC", "Resist electricity", "You resist electricity.", "You stop resisting electricity."),
    ("MUT_RES_FIRE", "Resist fire", "You resist fire.", "You stop resisting fire."),
    ("MUT_RES_LIGHT", "Resist light", "You resist light.", "You stop resisting light."),
    ("MUT_RES_DARK", "Resist darkness", "You resist darkness.", "You stop resisting darkness."),
    ("MUT_RES_SOUND", "Resist sound", "You resist sound.", "You stop resisting sound."),
    ("MUT_RES_CHAOS", "Resist chaos", "You resist chaos.", "You stop resisting chaos."),
    ("MUT_RES_DISEN", "Resist disenchant", "You resist disenchantment.", "You stop resisting disenchantment."),
    ("MUT_RES_SHARD", "Resist shards", "You resist shards.", "You stop resisting shards."),
    ("MUT_RES_NEXUS", "Resist nexus", "You resist nexus.", "You stop resisting nexus."),
    ("MUT_RES_NETHER", "Resist nether", "You resist nether.", "You stop resisting nether."),
]

# Bad mutations (41-65) - using placeholders for now as they were NULL in tables.c
bad_muts = [
    ("MUT_MINUS_INT", "Dullard", "You feel stupid.", "You feel less stupid."),
    ("MUT_MINUS_STR", "Weakling", "You feel weak.", "You feel less weak."),
    ("MUT_MINUS_CON", "Sickly", "You feel sickly.", "You feel less sickly."),
    ("MUT_MINUS_WIS", "Foolish", "You feel foolish.", "You feel less foolish."),
    ("MUT_MINUS_CHR", "Ugly", "You feel ugly.", "You feel less ugly."),
    ("MUT_MINUS_DEX", "Clumsy", "You feel clumsy.", "You feel less clumsy."),
    ("MUT_MINUS_SPEED", "Slow", "You feel slow.", "You feel less slow."),
    ("MUT_AGGRAVATE", "Aggravating", "You are aggravating.", "You are less aggravating."),
    ("MUT_MINUS_AC", "Vulnerable", "You feel vulnerable.", "You feel less vulnerable."),
    ("MUT_LEGLESS", "Legless", "Your legs shrivel away.", "Your legs grow back."),
    ("MUT_BLIND", "Blind", "You go blind.", "You can see again."),
    ("MUT_COWARD", "Cowardly", "You feel cowardly.", "You feel less cowardly."),
    ("MUT_HALLUC", "Hallucinating", "You start hallucinating.", "You stop hallucinating."),
    ("MUT_POISONED", "Poisoned", "You feel poisoned.", "You feel less poisoned."),
    ("MUT_CONFUSED", "Confused", "You feel confused.", "You feel less confused."),
    ("MUT_PARALYZED", "Paralyzed", "You feel paralyzed.", "You feel less paralyzed."),
    ("MUT_BLEEDING", "Bleeding", "You start bleeding.", "You stop bleeding."),
    ("MUT_PARASITES", "Parasites", "You are infested with parasites.", "You are no longer infested with parasites."),
    ("MUT_STUNNED", "Stunned", "You feel stunned.", "You feel less stunned."),
    ("MUT_TELEPORT", "Teleporting", "You start teleporting randomly.", "You stop teleporting randomly."),
    ("MUT_EXP_DRAIN", "Experience Drain", "You feel your life force draining away.", "You feel your life force returning."),
    ("MUT_MINUS_DEVICES", "Technophobe", "You feel uncomfortable with devices.", "You feel more comfortable with devices."),
    ("MUT_MINUS_SAVE", "Unlucky", "You feel unlucky.", "You feel less unlucky."),
    ("MUT_MINUS_STEALTH", "Loud", "You feel loud.", "You feel less loud."),
    ("MUT_MINUS_FIGHT", "Pacifist", "You feel aversion to fighting.", "You feel less aversion to fighting."),
]

new_muts = [
    ("MUT_ECHO_PULSE", "Echolocation Pulse", "You feel a thrumming in your mind.", "The thrumming in your mind stops."),
    ("MUT_CHITINOUS_CARAPACE", "Chitinous Carapace", "Your skin is an exceptionally thick carapace (+15 AC, inflexible).", "Your protective shell softens and flakes away."),
    ("MUT_REACTIVE_GILLS", "Reactive Gills", "Slits open on your neck, allowing you to breathe fluid (Dehydration, water breathing).", "Your gills merge back into your neck."),
]

print("const mutation_type mutation_info[MAX_MUTS] = {")
for mut in mutations:
    print(f'\t{{ {mut[0]}, "{mut[1]}", "{mut[2]}", "{mut[3]}" }},')

for mut in bad_muts:
    print(f'\t{{ {mut[0]}, "{mut[1]}", "{mut[2]}", "{mut[3]}" }},')

for mut in new_muts:
    print(f'\t{{ {mut[0]}, "{mut[1]}", "{mut[2]}", "{mut[3]}" }},')

# Fill the rest with NULL/0
for i in range(69, 100):
    print(f'\t{{ 0, NULL, NULL, NULL }},')
print("};")
