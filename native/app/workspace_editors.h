#pragma once
class QWidget;
namespace lordly {
class MovementTypesEditor;
class AttackEditor;
class CombatAnimationEditor;
class ShopEditor;
class CampaignEditor;
class EncounterEditor;
class CutsceneEditor;
class DialogueInspector;
class StoryFlagsEditor;
class NamesTextEditor;
class PortraitEditor;
class ArmyEditor;
class ArtEditor;
class CategoryIconEditor;
class AttackCaptionEditor;
class CombatEditor;
class SpriteEditor;
class EffectLibraryEditor;
class AudioEditor;
class ToolsEditor;
class TestingEditor;
class SaveEditor;

// Borrowed only during project installation. Registry callbacks capture the
// individual editors and are cleared before their owning pages are destroyed.
struct WorkspaceEditors {
    MovementTypesEditor *movement = nullptr;
    AttackEditor *attacks = nullptr;
    CombatAnimationEditor *animations = nullptr;
    ShopEditor *shops = nullptr;
    CampaignEditor *campaign = nullptr;
    EncounterEditor *encounters = nullptr;
    CutsceneEditor *scenes = nullptr;
    DialogueInspector *dialogue = nullptr;
    StoryFlagsEditor *flags = nullptr;
    NamesTextEditor *names = nullptr;
    PortraitEditor *portraits = nullptr;
    ArmyEditor *army = nullptr;
    ArtEditor *icons = nullptr;
    CategoryIconEditor *category = nullptr;
    AttackCaptionEditor *captions = nullptr;
    CombatEditor *combat = nullptr;
    SpriteEditor *sprites = nullptr;
    EffectLibraryEditor *effects = nullptr;
    AudioEditor *audio = nullptr;
    ToolsEditor *tools = nullptr;
    TestingEditor *testing = nullptr;
    SaveEditor *save = nullptr;
};
} // namespace lordly
