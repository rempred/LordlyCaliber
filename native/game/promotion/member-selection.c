    /* Mode 9 validates the effective class before locks and availability.
     * Only original named classes need the special related-class test. */
    if ((checks & 128) && member == ARMY_ORG_EMPTY_SLOT)
        return 8;
    if (!c->primary_class_id)
        return 0;
    if ((checks & 4) || ((checks & 256) && mode == 9)) {
        u8 primary = c->primary_class_id;
        u8 secondary = c->secondary_class_id;
        u8 related = lc_named_class_map[primary];
        int named = (u32)primary - 81U < 84U;
        int restricted = (u32)secondary - 36U < 3U;
        int invalid;
        if (!related)
            related = g_class_records[primary].related_class_id;
        invalid = (u32)related - 1U >= 41U;
        if ((checks & 256) && mode == 9) {
            if (named && invalid)
                return 9;
            if (restricted || (u32)secondary - 42U < 7U || (secondary >= 42 && invalid))
                return 10;
        }
        if ((checks & 4) && named && (restricted || invalid))
            return 3;
    }
