        ClassController *controller = CONTROLLER(g_army_org_workspace);
        ArmyOrgSelection *selection = ROSTER_CURSOR(g_army_org_workspace);
        for (index = 0; index < 2; ++index) {
            ArmyOrgSelectionCursor *cursor = &selection->lists[index];
            memset_00023780(cursor, sizeof(*cursor));
            cursor->duration = ARMY_ORG_EMPTY_SLOT;
        }
        controller->list = selection->lists[0].page = selection->lists[0].field_04 = 2;
        selection->lists[0].active = 14;
        controller->slot = controller->row = controller->column = controller->source = 0;
        selection->legion_slot = 0;
        reset_class_selection(selection);
        MENU_WORK->saved_18A = selection->member;
