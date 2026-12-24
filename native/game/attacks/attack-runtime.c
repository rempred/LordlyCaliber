/* Extension rules around the original attack consumers. The original amount
 * kernel retains defense, resistance, Luck, rounding, caps and event flags.
 * Spell-index ranges follow the byte-proven battle_attack_id_to_effect_id reader.
 */
#include "battle-state.h"
#include "game/battle_child_sprite.h"
int lc_original_amount(void *, void *, float, int, int, int);
int lc_original_single_amount(void *, void *, int, int, int);
int battle_compute_physical_attack_power(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_accuracy_power(BattleRosterRecord *);
int battle_compute_attack_amount(BattleRosterRecord *, BattleRosterRecord *, float, int, int, int);
int lc_effective_action(BattleRosterRecord *);
int lc_amount_override(BattleRosterRecord *, int);
static int lc_scaled_kind(BattleRosterRecord *source) {
    int scaling;
    if (!source)
        return -1;
    scaling = lc_attack_settings[lc_effective_action(source)].scaling;
    if (scaling == 1)
        return 0;
    if (scaling == 2)
        return 3;
    if (scaling == 3)
        return 4;
    return -1;
}

int lc_attack_spell_index(int action) {
    int id;
    id = action & 255;
    if (id >= 159)
        id = lc_attack_settings[id].animation;
    if ((u8)(id - 17) < 28)
        return (id + 80) & 255;
    if ((u8)(id + 110) < 8)
        return (id + 235) & 255;
    if ((u8)(id - 55) < 36)
        return (id + 201) & 255;
    if ((u8)(id - 91) < 54)
        return (id + 204) & 255;
    if ((u8)(id + 102) < 3)
        return (id + 138) & 255;
    return 1;
}

int lc_attack_amount(BattleRosterRecord *source, BattleRosterRecord *target, float power,
                     int secondary, int supplied, int flags) {
    int action, percent, prior, result, scaled;
    u8 priorKind = 0;
    prior = source ? source->action_id : 0;
    scaled = (secondary == 0 && source != 0) ? lc_scaled_kind(source) : -1;
    if (secondary == 0 && source != 0) {
        action = lc_effective_action(source);
        percent = lc_attack_settings[action].percent;
        if (percent != 100)
            power = (power * (float)percent) / 100.0f;
        if (lc_amount_override(source, action))
            source->action_id = action;
        if (scaled >= 0) {
            priorKind = source->action_kind;
            source->action_kind = (u8)scaled;
        }
    }
    result = lc_original_amount(source, target, power, secondary, supplied, flags);
    if (source) {
        source->action_id = prior;
        if (scaled >= 0)
            source->action_kind = priorKind;
    }
    return result;
}

int lc_attack_single_amount(BattleRosterRecord *actor, BattleRosterRecord *target, int secondary,
                            int fixed_amount, int flags) {
    int scaled, result;
    u8 priorKind = 0;
    scaled = (secondary == 0 && actor != 0) ? lc_scaled_kind(actor) : -1;
    if (scaled >= 0) {
        priorKind = actor->action_kind;
        actor->action_kind = (u8)scaled;
    }
    result = lc_original_single_amount(actor, target, secondary, fixed_amount, flags);
    if (scaled >= 0)
        actor->action_kind = priorKind;
    return result;
}

/* Battle actors and event arguments follow the carried accepted physical and
 * generic executors. Scratch is in the boot-loaded allocation, never an overlay.
 * The game constructs one action at a time. Each wrapper resets the context. */

int lc_attack_visual_program(int action, int original) {
    int value;
    if (action < 1 || action > 254)
        return original;
    value = lc_attack_settings[action].visual;
    return value ? value : original;
}
#define CTX (&lc_attack_scratch.context)
void *battle_roster_lookup_actor(u32);
int battle_roster_find_actor_index(void *);
void func_0022B06C(void *, u8 *);
void func_0022A7B8(void *, int, int, int, int, int);
void battle_command_insert_actor_only(int, int, void *);
void battle_command_insert_1_payload_word(int, int, void *, int);
void battle_command_insert_2_payload_words(int, int, void *, int, int);
void battle_command_insert_3_payload_words(int, int, void *, int, int, int);
void battle_command_insert_4_payload_words(int, int, void *, int, void *, void *, void *);
void battle_command_insert_6_payload_words(int, int, void *, int, int, int, int, int, int);
int battle_evaluate_playback_length(void *, int, int *);
u32 rand(void);
int func_00022e60(void);
int lc_original_melee(void *, int *);
int lc_original_ranged(void *, int *);
int lc_original_alternate(void *, int *);
int lc_original_anchor(void *);
int lc_original_ranged_anchor(void *);
void lc_original_hit(void *, int, int, int, int, u8, int, int);
void lc_original_targets(void *, u8, void *);
int lc_original_animation(int, int, int, int);
u8 lc_original_resolve(u8 *, int, int, int, u8, u16, u16, u16, u16);
u8 lc_original_spell_action(u8);
extern int (*lc_attack_group_functions[])(void *, int *);
int lc_attack_animation(int, int, int, int);

/* The accepted physical executors keep their own per-target calculations.
 * Grouped adaptations suppress only repeated attacker/projectile events and
 * translate their local clocks to the first target's impact. */
int lc_group_primary(void) {
    return !CTX->group || CTX->group->pass == 0;
}
int lc_group_impact(int time) {
    PhysicalGroup *g = CTX->group;
    if (!g)
        return 0;
    if (!g->pass) {
        g->impact = time;
        return 0;
    }
    return g->impact - time;
}
int lc_group_animation(int source, int owner, int action, int mode) {
    PhysicalGroup *g = CTX->group;
    int n, value;
    if (!g)
        return lc_attack_animation(source, owner, action, mode);
    n = g->poseAt++;
    if (g->pass && n < g->poseCount)
        return g->poses[n];
    value = lc_attack_animation(source, owner, action, mode);
    if (!g->pass && n < 2) {
        g->poses[n] = value;
        g->poseCount = n + 1;
    }
    return value;
}

int lc_effective_action(BattleRosterRecord *source) {
    return CTX->source == source ? CTX->action : (source->action_id & 255);
}
int lc_amount_override(BattleRosterRecord *source, int action) {
    int donor;
    const AttackRecord *data, *original;
    if (action == (source->action_id & 255))
        return 0;
    donor = lc_attack_settings[action].behavior;
    data = &lc_attack_records[action];
    original = &g_attack_table[donor];
    return data->element != original->element || data->field_06[2] != original->field_06[2];
}
const AttackSettings *lc_rules(BattleRosterRecord *source) {
    return &lc_attack_settings[lc_effective_action(source)];
}
int lc_behavior(int id) {
    return lc_attack_settings[(id & 255)].behavior;
}
int lc_animation_id(int id) {
    return lc_attack_settings[(id & 255)].animation;
}
/* Event 11 uses its spell byte only for the displayed action name. Retail
 * visual indices end below 159; new actions use their own ID as a name token.
 * Event 22 still receives the actual visual index, independently of the name. */
int lc_attack_name_token(BattleRosterRecord *source, int visual) {
    int action = lc_effective_action(source);
    return action >= 159 && action <= 254 ? action : visual;
}
u8 lc_attack_spell_action(u8 token) {
    return token >= 159 && token <= 254 ? token : lc_original_spell_action(token);
}
int lc_template(int id) {
    return (id >= 45 && id <= 54) || id == 145;
}
int lc_attack_template_choice(int action, int resolved) {
    const AttackMap *map;
    int i, count;
    if (action < 1 || action > 254)
        return resolved;
    map = lc_attack_settings[action].map;
    if (!map)
        return resolved;
    count = map->count;
    for (i = 0; i < count; i++)
        if (map->choices[i].source == resolved)
            return map->choices[i].replacement;
    return resolved;
}
int lc_attack_resolved_kind(int action) {
    return lc_attack_records[action & 255].category;
}

/* An explicit class/action selector wins. New actions otherwise inherit the
 * donor's class-specific route, including its alternate raw mode. */
int lc_attack_animation(int source, int owner, int action, int mode) {
    int pose;
    pose = lc_original_animation(source, owner, action, mode);
    if ((pose & 255) == 0x28 && action >= 159)
        pose = lc_original_animation(source, owner, lc_animation_id(action), mode);
    return pose;
}
u8 lc_attack_resolve(u8 *out, int source, int owner, int action, u8 element, u16 a, u16 b, u16 c,
                     u16 d) {
    u8 resolved, result;
    int donor, mapped;
    donor = lc_behavior(action);
    if ((action < 159 || !lc_template(donor)) && !lc_attack_settings[action].map)
        return lc_original_resolve(out, source, owner, action, element, a, b, c, d);
    resolved = action >= 159 ? donor : action;
    result = lc_original_resolve(&resolved, source, owner, resolved, element, a, b, c, d);
    mapped = lc_attack_template_choice(action, resolved);
    if (mapped != resolved)
        result = lc_attack_resolved_kind(mapped);
    if (out)
        *out = resolved == donor && mapped == resolved ? action : mapped;
    return result;
}

void lc_attack_begin(BattleRosterRecord *source) {
    CTX->source = source;
    CTX->action = source->action_id & 255;
    CTX->forced = -1;
    CTX->total = 0;
    CTX->last = 0;
    CTX->initialHP = source->hp;
    CTX->initialMaxHP = source->max_hp;
    CTX->hit = 0;
    CTX->time = source->scheduled_time;
    CTX->synthetic = 0;
    CTX->target = 0;
    CTX->targetHP = 0;
    CTX->group = 0;
    CTX->repeatVisual = 0;
    CTX->resultStarted = 0;
}
void lc_attack_spell_begin(BattleRosterRecord *source) {
    lc_attack_begin(source);
    CTX->repeatVisual = 1;
}
void lc_attack_group_begin(BattleRosterRecord *source, int action) {
    lc_attack_spell_begin(source);
    CTX->action = action & 255;
}
void lc_attack_pedra_begin(BattleRosterRecord *source) {
    lc_attack_spell_begin(source);
    CTX->synthetic = 1;
}
/* Return front/middle/rear-major cell in the target's own formation. */
int lc_attack_cell(BattleRosterRecord *actor) {
    int x, y;
    x = actor->formation_column;
    y = actor->formation_row;
    if (actor->battle_flags & 0x100)
        y = 2 - y;
    else {
        x = 2 - x;
        y -= 6;
    }
    if (x < 0 || x > 2 || y < 0 || y > 2)
        return -1;
    return y * 3 + x;
}
int lc_attack_target_list(BattleRosterRecord *source, int *ids, int anchor) {
    static const int aroundX[9] = {0, 1, -1, 0, 0, 1, -1, -1, 1};
    static const int aroundY[9] = {0, 0, 0, 1, -1, 1, 1, -1, -1};
    const AttackSettings *rules;
    BattleRosterRecord *actor, *selected;
    int i, n, pattern, side, cell, anchorCell, mask, same, main;
    int candidates[9], count, j, strikes, pick, originalAnchor, centerX, centerY, x, y;
    rules = lc_rules(source);
    pattern = rules->pattern;
    side = rules->side;
    if (pattern == 9)
        side = 3;
    main = lc_attack_records[lc_effective_action(source)].field_06[1];
    if (!side)
        side = (main == 2 || main == 5 || main == 6 || main == 11) ? 2 : 1;
    originalAnchor = anchor;
    selected = anchor >= 0 && anchor < 20 ? battle_roster_lookup_actor(anchor) : 0;
    /* Native damage targeting may have chosen an opponent even when the
     * authored rule targets allies or the user. Anchor on the requested side
     * before applying row/column filters, or a valid action can become empty. */
    if (side == 3)
        selected = source;
    else {
        same = selected ? ((selected->battle_flags ^ source->battle_flags) & 0x100) == 0 : 0;
        if (!selected || battle_actor_is_absent_or_has_flag_0(selected) ||
            lc_attack_cell(selected) < 0 || (side == 1 && same) || (side == 2 && !same)) {
            selected = 0;
            for (i = 0; i < 20; i++) {
                actor = battle_roster_lookup_actor(i);
                if (!actor || battle_actor_is_absent_or_has_flag_0(actor) ||
                    lc_attack_cell(actor) < 0)
                    continue;
                same = ((actor->battle_flags ^ source->battle_flags) & 0x100) == 0;
                if ((side == 1 && same) || (side == 2 && !same))
                    continue;
                selected = actor;
                anchor = i;
                break;
            }
        }
    }
    anchorCell = selected ? lc_attack_cell(selected) : 4;
    if (anchorCell < 0)
        anchorCell = 4;
    centerX = selected ? selected->formation_column : 1;
    centerY = selected ? selected->formation_row : 1;
    /* Native spells can anchor on a coordinate rather than an actor, including
     * an empty center. Retain an in-formation coordinate on the requested side. */
    if (pattern == 11 && side != 3 && originalAnchor >= 20 && originalAnchor < 87) {
        i = originalAnchor < 47 ? originalAnchor - 20 : originalAnchor - 47;
        j = originalAnchor < 47 ? 3 : 4;
        x = i % j;
        y = i / j;
        same = ((source->battle_flags & 0x100) != 0) == (y < 3);
        if (x < 3 && (y < 3 || (y >= 6 && y < 9)) &&
            ((side == 1 && !same) || (side == 2 && same))) {
            centerX = x;
            centerY = y;
            anchorCell = y < 3 ? (2 - y) * 3 + x : (y - 6) * 3 + 2 - x;
        }
    }
    mask = rules->mask;
    n = 0;
    if (!pattern)
        pattern = 1;
    for (i = 0; i < 20 && n < 9; i++) {
        actor = battle_roster_lookup_actor(i);
        if (!actor || battle_actor_is_absent_or_has_flag_0(actor))
            continue;
        same = ((actor->battle_flags ^ source->battle_flags) & 0x100) == 0;
        if ((side == 1 && same) || (side == 2 && !same) || (side == 3 && actor != source))
            continue;
        cell = lc_attack_cell(actor);
        if (cell < 0)
            continue;
        if (pattern == 9 && actor != source)
            continue;
        if (pattern >= 3 && pattern <= 5 && cell / 3 != pattern - 3)
            continue;
        if (pattern == 6 && cell % 3 != anchorCell % 3)
            continue;
        if (pattern == 7 && cell / 3 != anchorCell / 3)
            continue;
        if (pattern == 8 && cell / 3 != anchorCell / 3 && cell % 3 != anchorCell % 3)
            continue;
        if ((pattern == 10 || pattern == 11) &&
            (cell / 3 < anchorCell / 3 - 1 || cell / 3 > anchorCell / 3 + 1 ||
             cell % 3 < anchorCell % 3 - 1 || cell % 3 > anchorCell % 3 + 1))
            continue;
        if (pattern == 12 && !(mask & (1 << cell)))
            continue;
        ids[n++] = i;
    }
    if (pattern == 1 && n) {
        for (i = 0; i < n; i++)
            if (ids[i] == anchor) {
                ids[0] = anchor;
                break;
            }
        n = 1;
    }
    if (pattern == 11 && n) {
        /* Retail patterns 9/10 (00237E2C) enumerate these world-grid offsets,
         * then draw with replacement: first eligible actor weight 40, others
         * weight 15. Preserve that order and RNG, including mirrored sides.
         * The adapted executors separate up to 18 strikes from nine actors. */
        count = 0;
        for (i = 0; i < 9; i++)
            for (j = 0; j < n; j++) {
                actor = battle_roster_lookup_actor(ids[j]);
                if (actor->formation_column == centerX + aroundX[i] &&
                    actor->formation_row == centerY + aroundY[i]) {
                    candidates[count++] = ids[j];
                    break;
                }
            }
        if (!count)
            return 0;
        strikes = rules->strikes ? rules->strikes : 6;
        if (strikes > 18)
            strikes = 18;
        for (i = 0; i < strikes; i++) {
            pick = func_00022e60() % (40 + (count - 1) * 15);
            ids[i] = candidates[pick < 40 ? 0 : 1 + (pick - 40) / 15];
        }
        n = strikes;
    }
    return n;
}
/* Owned spell executors use a 240-byte packet with 20 storage slots. Native
 * services retain their original 128-byte/10-slot ABI; bridge at each call.
 * The editable strike limit is 18, leaving room for terminators. */
void lc_attack_expand_packet(AttackPacket *packet) {
    BattleDispatchDescriptor saved;
    int i, n;
    for (i = 0; i < sizeof(saved); i++)
        ((u8 *)&saved)[i] = ((u8 *)packet)[i];
    for (i = 0; i < sizeof(*packet); i++)
        ((u8 *)packet)[i] = 0;
    for (i = 0; i < 9; i++)
        packet->header[i] = saved.header[i];
    for (i = 0; i < 3; i++)
        packet->reserved[i] = saved.unknown09[i];
    n = saved.count;
    if (n < 0)
        n = 0;
    if (n > 10)
        n = 10;
    packet->count = n;
    for (i = 0; i < n; i++) {
        packet->ids[i] = saved.ids[i];
        packet->halfwords[i] = saved.halfwords[i];
        packet->primary[i] = saved.primary[i];
        packet->bytes[i] = saved.bytes[i];
        packet->values[i] = saved.values[i];
        packet->secondary[i] = saved.secondary[i];
    }
}
static void lc_evaluate_physical_combined_amounts(BattleDispatchDescriptor *descriptor,
                                                  BattleRosterRecord *first,
                                                  BattleRosterRecord *second,
                                                  BattleRosterRecord *third) {
    int average = 0, target_index, flags = 0;
    u8 priorKind = 0;
    if (first != 0) {
        priorKind = first->action_kind;
        first->action_kind = 0;
        average = battle_compute_accuracy_power(first);
        if (second != 0) {
            average += battle_compute_accuracy_power(second);
            if (third != 0) {
                average += battle_compute_accuracy_power(third);
                average /= 3;
            } else {
                average /= 2;
            }
        }
    }
    if (descriptor->header[1] == 2)
        flags |= 1;
    for (target_index = 0; target_index < descriptor->count; target_index++) {
        BattleRosterRecord *target;
        int highest, middle, lowest, swap, amount = 0, modifier = 0;
        if (descriptor->ids[target_index] >= 20)
            continue;
        target = battle_roster_lookup_actor(descriptor->ids[target_index]);
        highest = first != 0 ? battle_compute_physical_attack_power(first, target) : 0;
        middle = second != 0 ? battle_compute_physical_attack_power(second, target) : 0;
        lowest = third != 0 ? battle_compute_physical_attack_power(third, target) : 0;
        if (highest < middle) {
            swap = highest;
            highest = middle;
            middle = swap;
            if (middle < lowest) {
                swap = middle;
                middle = lowest;
                lowest = swap;
                if (highest < middle)
                    swap = highest;
                highest = middle;
                middle = swap;
            }
        } else if (middle < lowest) {
            swap = middle;
            middle = lowest;
            lowest = swap;
            if (highest < middle)
                swap = highest;
            highest = middle;
            middle = swap;
        }
        switch (descriptor->bytes[target_index]) {
        case 0:
            amount = battle_compute_attack_amount(first, target, (float)highest, 0, 0, flags);
            break;
        case 1:
            amount = battle_compute_attack_amount(first, target, (float)(highest / 2), 0, 0, flags);
            break;
        case 2:
            amount = battle_compute_attack_amount(first, target, (float)(highest + middle / 2), 0, 0, flags);
            break;
        case 3:
            amount = battle_compute_attack_amount(first, target, (float)((highest + middle + lowest) / 2), 0, 0, flags);
            break;
        case 4:
            amount = battle_compute_attack_amount(first, target, (float)(highest + middle), 0, 0, flags);
            break;
        case 5:
            amount = battle_compute_attack_amount(first, target, (float)(highest + middle + lowest / 2), 0, 0, flags);
            break;
        case 6:
            amount = battle_compute_attack_amount(first, target, (float)(highest + middle + lowest), 0, 0, flags);
            break;
        case 7:
            amount = battle_compute_attack_amount(first, target, (float)((highest + middle) / 2), 0, 0, flags);
            break;
        case 8:
            amount = battle_compute_attack_amount(first, target, (float)((highest + middle) / 4), 0, 0, flags);
            break;
        case 9:
            amount = battle_compute_attack_amount(first, target, (float)highest, 0, 0, flags) / 2;
            break;
        }
        switch (descriptor->halfwords[target_index]) {
        case 0:
            modifier = average;
            break;
        case 1:
            modifier = 0;
            break;
        case 2:
            modifier = 100;
            break;
        }
        descriptor->values[target_index] = amount;
        descriptor->halfwords[target_index] = modifier;
    }
    if (first != 0)
        first->action_kind = priorKind;
}

void lc_attack_calculate(AttackPacket *packet, BattleRosterRecord *source,
                         BattleRosterRecord *second, BattleRosterRecord *third) {
    BattleDispatchDescriptor native;
    int start, i, j, n, count, scaled;
    u8 priorKind = 0;
    count = packet->count;
    scaled = lc_scaled_kind(source);
    for (start = 0; start < count; start += 9) {
        for (i = 0; i < sizeof(native); i++)
            ((u8 *)&native)[i] = 0;
        for (i = 0; i < 9; i++)
            native.header[i] = packet->header[i];
        for (i = 0; i < 3; i++)
            native.unknown09[i] = packet->reserved[i];
        n = count - start;
        if (n > 9)
            n = 9;
        native.count = n;
        for (i = 0; i < n; i++) {
            j = start + i;
            native.ids[i] = packet->ids[j];
            native.halfwords[i] = packet->halfwords[j];
            native.primary[i] = packet->primary[j];
            native.bytes[i] = packet->bytes[j];
            native.values[i] = packet->values[j];
            native.secondary[i] = packet->secondary[j];
        }
        if (scaled == 0) {
            lc_evaluate_physical_combined_amounts(&native, source, second, third);
        } else {
            if (scaled > 0 && source != 0) {
                priorKind = source->action_kind;
                source->action_kind = (u8)scaled;
            }
            battle_evaluate_combined_attack_amounts(&native, source, second, third);
            if (scaled > 0 && source != 0)
                source->action_kind = priorKind;
        }
        for (i = 0; i < n; i++) {
            j = start + i;
            packet->halfwords[j] = native.halfwords[i];
            packet->primary[j] = native.primary[i];
            packet->bytes[j] = native.bytes[i];
            packet->values[j] = native.values[i];
            packet->secondary[j] = native.secondary[i];
        }
    }
}
void lc_attack_retarget_packet(void *storage, int action, BattleRosterRecord *source,
                               int expanded) {
    const AttackSettings *rules;
    const u8 *data;
    AttackPacket *packet = storage;
    int i, n, ids[18], anchor;
    u8 nativeMode, baseWeight;
    rules = &lc_attack_settings[action];
    if (!rules->pattern && !rules->side)
        return;
    /* Preserve native combined-caster power scaling when retargeting multi-caster
     * spells: patterns 2 and 5 combine 2 casters (selector 4), and patterns 3, 6,
     * and 8 combine 3 casters (selector 6). Single-caster spells have middle and
     * lowest equal to 0, so selectors 0, 4, and 6 all evaluate identically. */
    nativeMode = packet->header[8];
    baseWeight = 0;
    if (nativeMode == 2 || nativeMode == 5)
        baseWeight = 4;
    else if (nativeMode == 3 || nativeMode == 6 || nativeMode == 8)
        baseWeight = 6;
    /* Native anchor preference is retained when it is on the chosen side. */
    anchor = (*attack_target(source));
    n = lc_attack_target_list(source, ids, anchor);
    if (!expanded && n > 9)
        n = 9;
    for (i = 0; i < (expanded ? sizeof(*packet) : sizeof(BattleDispatchDescriptor)); i++)
        ((u8 *)packet)[i] = 0;
    data = lc_attack_records[action].field_06;
    for (i = 0; i < 8; i++)
        packet->header[i] = data[i];
    packet->header[8] = 10;
    packet->count = n;
    for (i = 0; i < n; i++) {
        packet->ids[i] = ids[i];
        if (expanded)
            packet->bytes[i] = baseWeight;
        else
            ((BattleDispatchDescriptor *)storage)->bytes[i] = baseWeight;
    }
    (*attack_target(source)) = n ? ids[0] : -1;
}
void lc_attack_retarget(void *packet, int action, BattleRosterRecord *source) {
    lc_attack_retarget_packet(packet, action, source, 1);
}
void lc_attack_targets(void *packet, u8 action, BattleRosterRecord *source) {
    lc_original_targets(packet, action, source);
    /* Preserve the public native-packet ABI for any unadapted caller. */
    lc_attack_retarget_packet(packet, action, source, 0);
}
void lc_attack_expanded_targets(AttackPacket *packet, u8 action, BattleRosterRecord *source) {
    lc_original_targets(packet, action, source);
    lc_attack_expand_packet(packet);
    lc_attack_retarget(packet, action, source);
}
void lc_attack_spell_visual_targets(int action, int *ids, int *flags) {
    /* Event22 is length-prefixed. Bit7 in its first secondary byte identifies
     * an authored repeat list to the adapted playback consumer. It is stripped
     * before a native effect sees the flags. Keep all repeated actors in order. */
    if (lc_attack_settings[action].pattern == 11 && ids[0] >= 0)
        flags[0] |= 128;
}
void lc_attack_visual_targets(int action, int *ids, int *flags) {
    int i, j, n;
    /* Effects still receive actors, not an oversized repeated-hit list. Keep
     * the retail <=9 path unchanged, and retain each actor's last nonzero flag. */
    if (lc_attack_settings[action].pattern != 11 || lc_attack_settings[action].strikes <= 9)
        return;
    n = 0;
    for (i = 0; i < 19 && ids[i] >= 0; i++) {
        for (j = 0; j < n; j++)
            if (ids[j] == ids[i])
                break;
        if (j == n) {
            ids[n] = ids[i];
            flags[n++] = flags[i];
        } else if (flags[i])
            flags[j] = flags[i];
    }
    ids[n] = -1;
    flags[n] = -1;
}
int lc_attack_anchor(BattleRosterRecord *source) {
    if (CTX->source == source && CTX->forced >= 0)
        return CTX->forced;
    return lc_original_anchor(source);
}
int lc_attack_ranged_anchor(BattleRosterRecord *source) {
    if (CTX->source == source && CTX->forced >= 0)
        return CTX->forced;
    return lc_original_ranged_anchor(source);
}
int lc_roll(int chance) {
    u32 a, b, c;
    if (chance <= 0)
        return 0;
    if (chance >= 100)
        return 1;
    a = rand();
    b = rand();
    c = rand();
    return ((((a << 18) & 0x0c000000) | (b << 15) | c) % 100) < (u32)chance;
}
/* Undead slaying uses the native lethal-result marker, rather than a new
 * ailment or instant death. Playback retains scripted/training safeguards. */
void lc_attack_target_begin(BattleRosterRecord *target) {
    CTX->target = target;
    CTX->targetHP = target->hp;
    CTX->resultStarted = 0;
}
void lc_attack_result_event(int event, int time, BattleRosterRecord *target, int kind, int high,
                            int low, int parameter, int group, int extra) {
    if (event == 0x1f && kind == 0 && CTX->source && lc_rules(CTX->source)->status == 7) {
        extra = 0;
        if (CTX->target == target && CTX->targetHP > 0 && target->hp == 0 &&
            battle_actor_secondary_class_is_45_to_48(target) &&
            lc_roll(lc_rules(CTX->source)->chance))
            extra = 7;
    }
    if (event == 0x1f && CTX->source && CTX->repeatVisual && target == CTX->target) {
        if (CTX->resultStarted)
            kind |= 128;
        CTX->resultStarted = 1;
    }
    battle_command_insert_6_payload_words(event, time, target, kind, high, low, parameter, group,
                                          extra);
}
/* Replay the same ailment events used by the native secondary-effect path.
 * No recovery timer is introduced; game status rules still own recovery. */
int lc_attack_status(BattleRosterRecord *target, int effect, int time) {
    u8 applied;
    int flags, pose, duration, amount;
    if (!target || !effect || battle_actor_is_absent_or_has_flag_0(target))
        return 0;
    if (effect == 16) {
        amount = target->hp;
        func_0022A7B8(target, 0, time, amount, 0, 0);
        lc_attack_result_event(0x1f, time, target, CTX->repeatVisual ? 0 : 0x50, amount >> 8,
                               amount & 255, 0, stream_tail()->group, 0);
        return 1;
    }
    if (!battle_effect_passes_protection_check(effect, target))
        return 0;
    flags = target->battle_flags;
    applied = effect;
    func_0022B06C(target, &applied);
    if (!applied)
        return 0;
    if (CTX->repeatVisual) {
        /* Secondary spell status belongs to the visual contact, after the main
         * result, not the predicted pose time. Otherwise a late petrification
         * can undo a cure that the calculation already applied after it. */
        lc_attack_result_event(0x1f, time, target, 32, flags & 0x3e, 0, 0, stream_tail()->group,
                               applied);
        return 1;
    }
    pose = 0;
    duration = 0;
    if (effect == 3) {
        battle_command_insert_1_payload_word(0x23, time, target, 255);
        pose = 0x26;
    }
    if (effect == 4) {
        battle_command_insert_1_payload_word(0x25, time, target, 255);
        pose = 0x22;
    }
    if (effect == 8) {
        battle_command_insert_3_payload_words(0x1a, time, target, 255, 0, 0);
        pose = 0x20;
    }
    if (effect == 10)
        battle_command_insert_1_payload_word(0x27, time, target, 255);
    if (effect == 5 || effect == 6)
        battle_command_insert_1_payload_word(effect + 0x24, time, target, 255);
    if ((effect == 10 || effect == 5 || effect == 6) && !(flags & 2)) {
        if (flags & 8) {
            battle_command_insert_2_payload_words(0x1d, time, target, 255, 0x20);
            pose = 0x20;
        } else if (flags & 4) {
            battle_command_insert_2_payload_words(0x1d, time, target, 255, 0x22);
            pose = 0x22;
        }
    }
    if (effect == 11) {
        battle_command_insert_1_payload_word(0x2b, time, target, 255);
        if (flags & 2) {
            battle_command_insert_1_payload_word(0x24, time, target, 255);
            pose = 0x27;
        } else if (flags & 8) {
            battle_command_insert_1_payload_word(0x1b, time, target, 255);
            pose = 0x21;
        } else if (flags & 4) {
            battle_command_insert_1_payload_word(0x26, time, target, 255);
            pose = 0x23;
        } else if (flags & 16)
            battle_command_insert_1_payload_word(0x28, time, target, 255);
    }
    if (pose)
        duration = battle_evaluate_playback_length(
            &((ChildView *)target->primary_children[0])->record, pose, 0);
    if (effect == 3 || (effect == 11 && (flags & 2)))
        duration += 22;
    if (effect == 3 || effect == 4 || effect == 8 || (effect == 11 && (flags & 2)))
        battle_command_insert_actor_only(0x2c, time + duration, target);
    if (target->scheduled_time < time + duration)
        target->scheduled_time = time + duration;
    return 1;
}
void lc_attack_record(BattleRosterRecord *source, BattleRosterRecord *target, int amount,
                      int before, int hit, int time) {
    const AttackSettings *rules;
    int lost, effect;
    if (CTX->source != source)
        return;
    rules = lc_rules(source);
    lost = before - target->hp;
    if (lost > 0)
        CTX->total += lost;
    CTX->last = amount;
    CTX->hit = 1;
    if (CTX->time < time)
        CTX->time = time;
    effect = rules->status;
    if (effect == 255 || !effect || effect == 7 || (rules->condition == 1 && !hit) ||
        (rules->condition == 2 && (!hit || target->hp != 0)))
        return;
    if (lc_roll(rules->chance))
        lc_attack_status(target, effect, time);
}
void lc_attack_finish(BattleRosterRecord *source, int time) {
    const AttackSettings *rules;
    int basis, amount, kind;
    rules = lc_rules(source);
    kind = rules->after;
    if (CTX->synthetic || (kind != 1 && kind != 2)) {
        CTX->source = 0;
        return;
    }
    basis = rules->basis == 1   ? CTX->last
            : rules->basis == 2 ? CTX->initialHP
            : rules->basis == 3 ? CTX->initialMaxHP
                                : CTX->total;
    amount = (basis * rules->after_percent) / 100;
    if (amount > 9999)
        amount = 9999;
    if (amount > 0 && !battle_actor_is_absent_or_has_flag_0(source)) {
        if (kind == 1) {
            amount = battle_actor_limit_hp_gain(source, amount);
            source->hp += amount;
            if (amount > 0)
                battle_command_insert_6_payload_words(0x1f, time, source,
                                                      CTX->repeatVisual ? 0x42 : 0x52, amount >> 8,
                                                      amount & 255, 0, stream_tail()->group, 0);
        } else {
            func_0022A7B8(source, 0, time, amount, 0, 0);
            battle_command_insert_6_payload_words(0x1f, time, source,
                                                  CTX->repeatVisual ? 0x40 : 0x50, amount >> 8,
                                                  amount & 255, 0, stream_tail()->group, 0);
        }
    }
    CTX->source = 0;
}
void lc_attack_hit(BattleRosterRecord *target, int offset, int time, int amount, int parameter,
                   u8 flags, int mode, int adjust) {
    BattleRosterRecord *source;
    int effect, before, calculated;
    source = CTX->source;
    if (!source) {
        lc_original_hit(target, offset, time, amount, parameter, flags, mode, adjust);
        return;
    }
    before = target->hp;
    calculated = amount;
    effect = lc_attack_records[CTX->action].field_06[1];
    if (effect == 1) {
        if (lc_rules(source)->status == 7 && before > 0 && amount >= before &&
            battle_actor_secondary_class_is_45_to_48(target) && lc_roll(lc_rules(source)->chance))
            flags |= 0x10;
        lc_original_hit(target, offset, time, amount, parameter, flags, mode, adjust);
    } else if (effect == 2) {
        amount = battle_actor_limit_hp_gain(target, amount);
        target->hp += amount;
        battle_command_insert_6_payload_words(0x1f, time, target, 0x52, amount >> 8, amount & 255,
                                              parameter, stream_tail()->group, 0);
    } else if (effect)
        lc_attack_status(target, effect, time);
    lc_attack_record(source, target, calculated, before, 1, time);
}
int lc_attack_physical(BattleRosterRecord *source, int *time, int route) {
    int ids[18], n, i, result, count, anchor, hit;
    int shared, start, latest, ready, primaryTarget, primaryTiming[3], j;
    int nearest, distance, bestDistance, dx, dy;
    PhysicalGroup group;
    int visualIds[20], visualFlags[20], visualSource[2], visualCount, visualSlot;
    BattleRosterRecord *target;
    const AttackSettings *rules;
    rules = lc_rules(source);
    lc_attack_begin(source);
    count = source->actions_used;
    result = 0;
    visualCount = 0;
    visualSlot = rules->visual;
    if (rules->pattern || rules->side) {
        anchor = route == 1 ? lc_original_ranged_anchor(source) : lc_original_anchor(source);
        n = lc_attack_target_list(source, ids, anchor);
    } else {
        ids[0] = -1;
        n = 1;
    }
    shared = rules->shared == 1 && n > 1;
    if (shared && route != 1) {
        /* Actor IDs are roster order, not formation order. The shared melee
         * movement/strike must approach the closest affected actor. Use the
         * common battle-grid coordinates (already mirrored for each side).
         * Keep the native anchor on a distance tie and retain every victim. */
        nearest = 0;
        bestDistance = 0x7fffffff;
        for (i = 0; i < n; i++) {
            target = battle_roster_lookup_actor(ids[i]);
            dx = target->formation_column - source->formation_column;
            dy = target->formation_row - source->formation_row;
            distance = dx * dx + dy * dy;
            if (distance < bestDistance || (distance == bestDistance && ids[i] == anchor)) {
                nearest = i;
                bestDistance = distance;
            }
        }
        j = ids[nearest];
        for (i = nearest; i > 0; i--)
            ids[i] = ids[i - 1];
        ids[0] = j;
    }
    start = *time;
    latest = *time;
    ready = source->scheduled_time;
    primaryTarget = (*attack_target(source));
    if (shared) {
        if (start < ready)
            start = ready;
        for (i = 0; i < n; i++) {
            target = battle_roster_lookup_actor(ids[i]);
            if (target && start < target->scheduled_time)
                start = target->scheduled_time;
        }
        group.pass = 0;
        group.impact = start;
        group.poseCount = 0;
        group.poseAt = 0;
        CTX->group = &group;
    }
    for (i = 0; i < n; i++) {
        CTX->forced = ids[i];
        CTX->hit = 0;
        source->actions_used = count;
        if (shared) {
            group.pass = i;
            group.poseAt = 0;
            source->scheduled_time = start;
            *time = start;
            result |= lc_attack_group_functions[route](source, time);
            if (!i) {
                primaryTarget = (*attack_target(source));
                for (j = 0; j < 3; j++)
                    primaryTiming[j] = attack_timing(source)->duration[j];
            }
            if (ready < source->scheduled_time)
                ready = source->scheduled_time;
            if (latest < *time)
                latest = *time;
        } else if (route == 0)
            result |= lc_original_melee(source, time);
        else if (route == 1)
            result |= lc_original_ranged(source, time);
        else
            result |= lc_original_alternate(source, time);
        hit = CTX->hit;
        target = battle_roster_lookup_actor((*attack_target(source)));
        if (target && visualSlot && visualCount < 18) {
            visualIds[visualCount] = battle_roster_find_actor_index(target);
            visualFlags[visualCount++] = 0;
        }
        if (!hit && target)
            lc_attack_record(source, target, 0, target->hp, 0,
                             shared ? group.impact : target->scheduled_time);
        if (shared && target && latest < target->scheduled_time)
            latest = target->scheduled_time;
    }
    if (shared) {
        (*attack_target(source)) = primaryTarget;
        for (j = 0; j < 3; j++)
            attack_timing(source)->duration[j] = primaryTiming[j];
        source->scheduled_time = ready > latest ? ready : latest;
        *time = latest;
        CTX->group = 0;
    }
    source->actions_used = count + 1;
    if (visualSlot && visualCount) {
        visualSource[0] = battle_roster_find_actor_index(source);
        visualSource[1] = -1;
        visualIds[visualCount] = -1;
        visualFlags[visualCount] = -1;
        lc_attack_visual_targets(CTX->action, visualIds, visualFlags);
        battle_command_insert_4_payload_words(0x16,
                                              shared ? group.impact : (*time > 0 ? *time - 1 : 0),
                                              0, visualSlot, visualSource, visualIds, visualFlags);
    }
    lc_attack_finish(source, *time);
    return result;
}
int lc_attack_melee(BattleRosterRecord *source, int *time) {
    return lc_attack_physical(source, time, 0);
}
int lc_attack_ranged(BattleRosterRecord *source, int *time) {
    return lc_attack_physical(source, time, 1);
}
int lc_attack_alternate(BattleRosterRecord *source, int *time) {
    return lc_attack_physical(source, time, 2);
}
