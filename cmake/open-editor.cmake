# SPDX-License-Identifier: GPL-2.0-or-later
# The editor and player must compile the same model with their own authoring/gameplay flags.
include(cmake/editor-png.cmake)
add_library(dc-editor-model OBJECT EXCLUDE_FROM_ALL
  src/Shared/MessageMap.cpp
  src/Shared/ramfile.cpp
  src/UAFWinEd/AccessDlg.cpp
  src/UAFWinEd/EditorDialogViewport.cpp
  src/UAFWinEd/Addnpc.cpp
  src/UAFWinEd/AddSpecialObject.cpp
  src/UAFWinEd/AnimationStyle.cpp
  src/UAFWinEd/AskSureDlg.cpp
  src/Shared/ASL.cpp
  src/UAFWinEd/AttibuteDataEdit.cpp
  src/UAFWinEd/AttributeSelect.cpp
  src/UAFWinEd/BkGndPicDlg.cpp
  src/UAFWinEd/Buttons.cpp
  src/UAFWinEd/Campevnt.cpp
  src/UAFWinEd/Cbattres.cpp
  src/Shared/Char.cpp
  src/UAFWinEd/CharacterEditor.cpp
  src/UAFWinEd/Chardlg.cpp
  src/UAFWinEd/ChooseCombatMonsters.cpp
  src/UAFWinEd/ChooseMonster.cpp
  src/UAFWinEd/ChooseNPC.cpp
  src/UAFWinEd/ChooseOptions.cpp
  src/UAFWinEd/ChooseSpeclAbDlg.cpp
  src/UAFWinEd/ChurchDlg.cpp
  src/Shared/class.cpp
  src/UAFWinEd/ClassDlg.cpp
  src/UAFWinEd/Colorbox.cpp
  src/UAFWinEd/CombatEvent.cpp
  src/UAFWinEd/CombatMonsterDetails.cpp
  src/Shared/ConfigFile.cpp
  src/UAFWinEd/CombatTreasureDlg.cpp
  src/UAFWinEd/CrossReferenceDlg.cpp
  src/UAFWinEd/Dbutils.cpp
  src/UAFWinEd/DesignList.cpp
  src/UAFWinEd/DesignStatsDlg.cpp
  src/UAFWinEd/DiffLvlData.cpp
  src/UAFWinEd/DiffLvlSettings.cpp
  src/UAFWinEd/DlgPicture.cpp
  src/UAFWinEd/EditAttributes.cpp
  src/UAFWinEd/EditBGSlots.cpp
  src/UAFWinEd/EditorOptions.cpp
  src/UAFWinEd/EditText.cpp
  src/UAFWinEd/EditWallSlots.cpp
  src/UAFWinEd/GeneratedWallArt.cpp
  src/UAFWinEd/WallTexture.cpp
  src/UAFWinEd/WallTextureDlg.cpp
  src/UAFWinEd/GameToolsDlg.cpp
  src/UAFWinEd/GameValidation.cpp
  src/UAFWinEd/GameExport.cpp
  src/UAFWinEd/Encnter.cpp
  src/UAFWinEd/EntryPointDlg.cpp
  src/UAFWinEd/EventViewer.cpp
  src/Shared/FileParse.cpp
  src/Shared/GameEvent.cpp
  src/UAFWinEd/FlowControl.cpp
  src/UAFWinEd/GameResChange.cpp
  src/Shared/GameRules.cpp
  src/UAFWinEd/GetMoney.cpp
  src/UAFWinEd/GetMoneySackData.cpp
  src/UAFWinEd/Givedmg.cpp
  src/UAFWinEd/Giveexp.cpp
  src/Shared/GlobalData.cpp
  src/UAFWinEd/GlobalDataDlg.cpp
  src/Shared/Globals.cpp
  src/UAFWinEd/GlobalSndChooser.cpp
  src/UAFWinEd/Globtext.cpp
  src/Shared/GPDLcomp.cpp
  src/Shared/GPDLexec.cpp
  src/Shared/Graphics.cpp
  src/UAFWinEd/HealParty.cpp
  src/UAFWinEd/Help.cpp
  src/UAFWinEd/IconPicDlg.cpp
  src/UAFWinEd/IconPicPoolDlg.cpp
  src/UAFWinEd/ImportFRUAData.cpp
  src/UAFWinEd/ImportWarning.cpp
  src/UAFWinEd/ItemDB.cpp
  src/UAFWinEd/ItemDBDlg.cpp
  src/UAFWinEd/Itemdlg.cpp
  src/UAFWinEd/ItemEditor.cpp
  src/UAFWinEd/ItemKeyQuestDlg.cpp
  src/Shared/Items.cpp
  src/UAFWinEd/JournalAddEventDlg.cpp
  src/UAFWinEd/JournalDataDlg.cpp
  src/UAFWinEd/JournalEntryDlg.cpp
  src/Shared/DesignRecovery.cpp
  src/Shared/Level.cpp
  src/UAFWinEd/LogicBlock.cpp
  src/UAFWinEd/MagicalItemProp.cpp
  src/UAFWinEd/MainFrm.cpp
  src/UAFWinEd/Mapstyle.cpp
  src/Shared/Money.cpp
  src/UAFWinEd/MoneyConfigDlg.cpp
  src/Shared/Monster.cpp
  src/UAFWinEd/MonsterAttackDetails.cpp
  src/UAFWinEd/MonsterAttacksDlg.cpp
  src/UAFWinEd/MonsterDBDlg.cpp
  src/UAFWinEd/MonsterEditor.cpp
  src/UAFWinEd/Npcsays.cpp
  src/Shared/Party.cpp
  src/UAFWinEd/PassTimeDlg.cpp
  src/UAFWinEd/Password.cpp
  src/Shared/PicData.cpp
  src/Shared/PicSlot.cpp
  src/UAFWinEd/PlayMovieDlg.cpp
  src/Shared/Property.cpp
  src/UAFWinEd/PreviewFileDlg.cpp
  src/UAFWinEd/QButtonOptions.cpp
  src/UAFWinEd/QListOptions.cpp
  src/UAFWinEd/QuestEventData.cpp
  src/UAFWinEd/QuestionYesNoData.cpp
  src/UAFWinEd/RandomEvent.cpp
  src/Shared/regexp.cpp
  src/UAFWinEd/Removnpc.cpp
  src/UAFWinEd/RequestFilename.cpp
  src/Shared/RunTimeIF.cpp
  src/UAFWinEd/ScrollPicDlg.cpp
  src/UAFWinEd/SearchParamDlg.cpp
  src/UAFWinEd/SelectLevel.cpp
  src/UAFWinEd/SelectPicDlg.cpp
  src/UAFWinEd/Shopdlg.cpp
  src/UAFWinEd/SmallPicDlg.cpp
  src/UAFWinEd/SmallPicPoolDlg.cpp
  src/UAFWinEd/SmallTownEvent.cpp
  src/UAFWinEd/SoundChooser.cpp
  src/UAFWinEd/SoundEventDlg.cpp
  src/Shared/SoundMgr.cpp
  src/Shared/Specab.cpp
  src/UAFWinEd/Script.cpp
  src/UAFWinEd/SpecAbMsgEnter.cpp
  src/UAFWinEd/SpecAbMsgs.cpp
  src/UAFWinEd/SpecialItemDlg1.cpp
  src/UAFWinEd/SpecialKeyBlockage.cpp
  src/Shared/Spell.cpp
  src/UAFWinEd/SpellAttribute.cpp
  src/UAFWinEd/SpellDBDlgEx.cpp
  src/UAFWinEd/Spelldlg.cpp
  src/UAFWinEd/SpellEditor.cpp
  src/Shared/CrashDiagnostics.cpp
  src/UAFWinEd/StartingEquipDlg.cpp
  src/UAFWinEd/StepEventDlg.cpp
  src/Shared/taglist.cpp
  src/UAFWinEd/TakePartyItems.cpp
  src/UAFWinEd/Tavdlg.cpp
  src/UAFWinEd/TavernTalesDlg.cpp
  src/UAFWinEd/TeleportDlg.cpp
  src/UAFWinEd/TestPartySelectDlg.cpp
  src/UAFWinEd/TextEvent.cpp
  src/Shared/Timer.cpp
  src/UAFWinEd/TitleScreenConfig.cpp
  src/UAFWinEd/TitleScreenData.cpp
  src/UAFWinEd/Tour.cpp
  src/UAFWinEd/Traindlg.cpp
  src/Shared/traits.cpp
  src/UAFWinEd/TransferEvent.cpp
  src/UAFWinEd/UAFWinEd.cpp
  src/UAFWinEd/UAFWinEdDoc.cpp
  src/UAFWinEd/UAFWinEdView.cpp
  src/UAFWinEd/UAImport.cpp
  src/UAFWinEd/UtilitiesEventData.cpp
  src/UAFWinEd/VaultEvent.cpp
  src/UAFWinEd/VersionDlg.cpp
  src/Shared/Viewport.cpp
  src/UAFWinEd/WallPicDlg.cpp
  src/UAFWinEd/WhoPaysDlg.cpp
  src/UAFWinEd/WhoTriesDlg.cpp
  src/UAFWinEd/EditorFolderPicker.cpp
  src/UAFWinEd/Zonedlg.cpp
  src/foss/archive/design_identity.cpp
  src/foss/editor/EditorDockBar.cpp
  src/foss/editor/EditorHost.cpp
  src/foss/editor/EditorControls.cpp
  src/foss/compat/CompatArchive.cpp
  src/foss/compat/CompatWindow.cpp
)
target_include_directories(dc-editor-model PUBLIC src/foss/editor src/foss/compat src/Shared src/UAFWinEd src/UAFWin "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(dc-editor-model PUBLIC UAFEDITOR DC_OPEN_EDITOR DC_FOSS_GRAPHICS DC_NO_MOVIES
  SIMPLE_STRUCTURE WIN32_LEAN_AND_MEAN NOMINMAX _WINDOWS _MBCS WINVER=0x0A00 _WIN32_WINNT=0x0A00)
target_compile_options(dc-editor-model PUBLIC
  $<$<COMPILE_LANGUAGE:CXX>:-fms-extensions;-fdelayed-template-parsing;-mms-bitfields;-Wno-everything;-Werror=non-pod-varargs;-ferror-limit=24>)
target_link_libraries(dc-editor-model PUBLIC dc-editor-png dc-player-graphics dc-winaudio dc_archive
  SDL3::SDL3-shared winmm user32 gdi32 ole32 oleaut32 uuid advapi32 shell32 shlwapi
  ws2_32 comctl32 comdlg32 gdiplus msimg32 version dbghelp bcrypt)
add_executable(DungeonCraftEditorOpen WIN32 EXCLUDE_FROM_ALL src/UAFWinEd/UAFWinEd.rc src/foss/editor/EditorStamp.rc)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/dc-editor-source.txt" CONTENT "6bcc9bf3951165f850c54604747ff2d65b91fb11")
set_property(SOURCE src/foss/editor/EditorStamp.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/dc-editor-source.txt")
target_include_directories(DungeonCraftEditorOpen PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(DungeonCraftEditorOpen PRIVATE dc-editor-model)
target_link_options(DungeonCraftEditorOpen PRIVATE "-Wl,-Map,$<TARGET_FILE_DIR:DungeonCraftEditorOpen>/DungeonCraftEditorOpen.map")
if(DC_OPEN_LINK_TRACE)
  target_link_options(DungeonCraftEditorOpen PRIVATE -Wl,--verbose)
endif()
add_custom_command(TARGET DungeonCraftEditorOpen POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
  "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:DungeonCraftEditorOpen>" VERBATIM)

if(BUILD_TESTING)
  add_executable(dc-editor-dialog-contract EXCLUDE_FROM_ALL tests/foss/editor_dialogs.cpp
    src/UAFWinEd/UAFWinEd.rc src/foss/editor/EditorControls.cpp src/foss/compat/CompatWindow.cpp)
  target_compile_definitions(dc-editor-dialog-contract PRIVATE DC_OPEN_EDITOR NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(dc-editor-dialog-contract PRIVATE src/foss/editor src/foss/compat src/UAFWinEd "${CMAKE_SOURCE_DIR}")
  target_link_libraries(dc-editor-dialog-contract PRIVATE comdlg32 comctl32 gdi32 shlwapi shell32 user32)
  add_test(NAME editor-native-dialogs COMMAND dc-editor-dialog-contract)
  # Same generator, registered wall layouts and projection tests as the native editor.
  add_executable(dc-editor-wall-test EXCLUDE_FROM_ALL tests/native/wall-texture.cpp src/UAFWinEd/WallTexture.cpp)
  target_link_libraries(dc-editor-wall-test PRIVATE dc-engine-model dc-editor-png)
endif()

include(cmake/editor-resources.cmake)

