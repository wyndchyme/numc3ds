/* NuMC3DS seam table
   
   subsystems: alloc, string, nbt, level, weather, block, item, inventory,
               entity, selector, player, mob, network, ui, screen, world,
               factory, spawn, enchant, gamerule, teleport, sound, event,
               misc, arm */
#ifndef NUMC3DS_SEAMS_H
#define NUMC3DS_SEAMS_H

#define SEAM_GlobalRenderedFrameCounter 0x00A34324u
#define SEAM_AppendGpuBufferDataAtCursor 0x004FD7E0u
#define SEAM_SubmitGpuBufferCacheCommand 0x004C823Cu
#define SEAM_GspGpuSubmitGxCommand 0x004C7E4Cu
#define SEAM_LockGspGpuState 0x004C8B7Cu
#define SEAM_UnlockGspGpuState 0x004C8B8Cu
#define SEAM_AdvanceGpuBufferFrameAndResetCursors 0x004FCF10u
#define SEAM_ProcessDeferredGpuResourceFreeQueue 0x00509DA0u

#define SEAM_GamePadRemappingLayout_ctor 0x0044B3F0u
#define SEAM_RemappingLayout_resetToDefault 0x002D80D4u
#define SEAM_RemappingKeys_assign 0x00908760u
#define SEAM_RemappingKeys_dtor 0x0090871Cu
#define SEAM_GamePadLayout_resetToDefault 0x002172ACu
#define SEAM_Hid_enableSelectButtonRetailGuard 0x0010BC28u
#define SEAM_Options_ctor 0x0063547Cu
#define SEAM_Options_dtor 0x006355D8u
#define SEAM_Options_parseControllerBindings 0x00631AACu
#define SEAM_OptionItem_ctor 0x001A0AB4u
#define SEAM_Options_saveBindingsCall 0x00635034u
#define SEAM_FileManager_writeWrapped 0x001DFFACu
#define SEAM_FileManager_tryInitializeFileStream 0x0012D014u
#define SEAM_FileManager_lockFileStreamSlot 0x00121A3Cu
#define SEAM_FileManager_flushBufferedFileWrite 0x00189384u
#define SEAM_FileManager_writeBufferedFileDataSync 0x0018B2C8u
#define SEAM_FileManager_writeWrappedCleanup 0x001E011Cu
#define SEAM_FileManager_writeStreamDestroy 0x007464D0u
#define SEAM_Options_finishSave 0x00635038u
#define SEAM_Options_finishSaveResume 0x00635040u
#define SEAM_SaveFileStringPairVector_append 0x008FBB20u
#define SEAM_MinecraftInputMappingFactory_initializeLayoutCall 0x004A5B5Cu
#define SEAM_MinecraftInputMappingFactory_addSlotBinding 0x0049DBF4u
#define SEAM_MinecraftInputMappingFactory_configure 0x0049DF40u
#define SEAM_MinecraftInputMappingFactory_dtor 0x004A6A3Cu
#define SEAM_ControllerButtonMapping_append 0x008F47D4u
#define SEAM_ControllerTriggerMapping_append 0x008F5334u
#define SEAM_InputEventQueue_dequeue 0x002CB474u
#define SEAM_InputHandler_dtor 0x001CCED8u
#define SEAM_OptionsScreen_dtor 0x00236E0Cu
#define SEAM_ScrollGuiElementContainer_rebuildLayout 0x0042B1F8u
#define SEAM_Screen_getButtonGlyphRect 0x00471194u
#define SEAM_Screen_blitButtonGlyph 0x0028BD18u
#define SEAM_ControllerGlyphTextureHash 0x00ABFD34u

#define SEAM_createConfig 0x00139774u
#define SEAM_ControllerMapping_assign 0x003BEC28u
#define SEAM_ControllerMapping_dtor 0x003BEB14u
#define SEAM_CreateNormalControllerMapping 0x004A3AD4u

/* the retired splash routine reserves this area for native-range call redirects */
#define SEAM_ExternalLoader_bridge 0x00461F40u
#define SEAM_PluginLoader_headerBase 0x07000000u
#define SEAM_PluginLoader_heapBase 0x06000000u
#define SEAM_Level_construct 0x005CF478u
#define SEAM_HookCallVeneerBase 0x00461FC0u
#define SEAM_HookCallVeneerCount 0x000000F0u

#define SEAM_Heap_allocWithSelector 0x0011493Cu
#define SEAM_Heap_alloc 0x0011494Cu
#define SEAM_Heap_free 0x001146E8u
#define SEAM_GameHeap_state 0x00A30D08u
#define SEAM_GameHeap_tryAllocate 0x0010BA88u
#define SEAM_SdkRecursiveMutex_lock 0x00123170u
#define SEAM_SdkRecursiveMutex_unlock 0x001231B0u
#define SEAM_Sdk_addressArbiter 0x00A35768u
#define SEAM_RenderDevice_graphicsAllocateCall 0x004F9680u
#define SEAM_RenderDevice_allocateResourceMemory 0x004F95E4u   /* device, location, usage, ?, size */
#define SEAM_RenderDevice_allocateGraphicsResource 0x004F95B4u /* location, usage, ?, size */
#define SEAM_RenderDevice_allocateGraphicsResourceReturn 0x004F95E0u
#define SEAM_gstd_allocator_allocate 0x001010CBu
#define SEAM_gstd_allocator_deallocate 0x001007D1u
#define SEAM_operator_new 0x002FF4EDu
#define SEAM_operator_delete 0x002FF2F0u
#define SEAM_Item_ctor 0x005790A4u
#define SEAM_game_alloc_selector 0x00994898u /* data: allocation descriptor */

#define SEAM_gstd_memset 0x00121678u /* zero-fill: destination, byte count */

#define SEAM_StrCtor 0x002FF221u
#define SEAM_StrDtor 0x002FEBBDu
#define SEAM_StrAssign 0x002FFFD9u
#define SEAM_gstd_string_compare 0x00137850u
#define SEAM_gstd_string_init \
    0x002FF221u /* gstd_string_init is Thumb, callers reach it via blx rN, so bit0 must be set */
#define SEAM_gstd_string_allocate                                                      \
    0x002FEB29u /* gstd_string_allocate is Thumb, an even address would decode as ARM. \
                 */
#define SEAM_gstd_string_copyCtor                                                                                  \
    0x002FF261u /* gstd_string_copyCtor is Thumb, its ARM thunk at 0x002FF258 uses adr r12,0x2FF261 followed by bx \
                   r12 */
#define SEAM_gstd_memcmp 0x00101B44u
#define SEAM_SignedDivide 0x003021F0u
#define SEAM_aeabi_uidivmod 0x002FFF64u
#define SEAM_StringUtils_hashCode 0x0012A814u
#define SEAM_Localization_get 0x0011D954u
#define SEAM_LanguageTable_lookupHash 0x0012DD18u
#define SEAM_Language_get_lookupMain 0x0012A958u
#define SEAM_Language_get_lookupArgument 0x0012A9DCu
#define SEAM_GetActiveLocaleResourcePointer 0x0055FBF4u
#define SEAM_CopyLocaleSharedStringFromRecord 0x006B33D0u
#define SEAM_ResourcePackManager_findAllTexturesInUse 0x0070144Cu
#define SEAM_Vector_pushBackResourceLocation 0x008F1C94u
#define SEAM_MainMenuScreen_ctor 0x0026F8F4u
#define SEAM_MainMenuScreen_render 0x0026E628u
#define SEAM_StartMenuScreen_vtable 0x009B15A4u
#define SEAM_MainMenuScreen_dtor 0x0026FA34u
#define SEAM_MainMenuScreen_buttonPressed 0x0026E840u /* dispatches stock button ids 0-6 from +0x78 */
#define SEAM_MainMenuLayoutLoadCallback 0x0026EDA4u   /* creates the seven stock IconButtons */
#define SEAM_IconButton_drawLabel 0x005D67D4u
#define SEAM_MainMenu_patchPopupReleaseVersion 0x0026EB28u /* MOV r0,9 before last-seen comparison */
#define SEAM_MainMenu_patchPopupDismissVersion 0x0026E9E8u /* MOV r0,9 before native options save */
#define SEAM_MainMenu_patchPopupBuild 0x0026EB1Cu
#define SEAM_MainMenu_patchPopupBuildCall 0x0026F7BCu
#define SEAM_MainMenu_patchPopupTitleCall 0x0026EB70u
#define SEAM_MainMenu_patchPopupMessageCall 0x0026EBB0u
#define SEAM_MainMenu_patchPopupControllerTips 0x0026E668u
#define SEAM_MainMenu_handleMenuRelease 0x0026E9B0u
#define SEAM_ScreenChooser_openMainMenuScreen 0x0023CA1Cu
#define SEAM_ScreenChooser_openPatchNotesScreen 0x0023D7DCu
#define SEAM_PatchNotes_parseEntriesCall 0x0033A724u
#define SEAM_PatchNotes_parseEntries 0x00339EBCu
#define SEAM_PatchNotes_entryLocalizationCall 0x002D639Cu
#define SEAM_PatchNotesScreen_render 0x0033A754u
#define SEAM_PatchNotesScreen_setup 0x0033A254u
#define SEAM_PatchNotes_versionColorLiteral 0x00339ACCu      /* version-label color in top render pass */
#define SEAM_PatchNotes_versionShadowInstruction 0x00339AA8u /* MOV r12,0 is the shadow argument */
#define SEAM_gstd_snprintfBuffered 0x00100B89u

/* world_transfer registers the SDK sdmc: archive alias, canonical extdata save paths retain their native
   FileManager mapping */
#define SEAM_nn_fs_RegisterArchive 0x00122868u
#define SEAM_nn_fs_OpenSpecialArchiveRaw 0x00122BB4u
#define SEAM_nn_fs_FindArchiveWide 0x001335FCu
#define SEAM_nn_fs_FindArchiveChar 0x007E33B4u
#define SEAM_RomFsArchive_vtable 0x009D90DCu
#define SEAM_nn_fs_SetSdmcEjectionFatal 0x004AB6CCu
#define SEAM_nn_fs_TryReadFile 0x0011B060u
#define SEAM_nn_fs_TryWriteFile 0x004AC684u
#define SEAM_nn_fs_TryReadDirectory 0x004AC890u
#define SEAM_nn_fs_FileClose 0x004ACC38u
#define SEAM_nn_fs_DirectoryClose 0x004ACEE8u
#define SEAM_nn_fs_FileManagerTryInitializeFile 0x001226FCu
#define SEAM_nn_fs_FileManagerTryInitializeDirectory 0x00132844u
#define SEAM_nn_fs_FileManagerTryCreateFile 0x004AC6E8u
#define SEAM_nn_fs_FileManagerTryCreateDirectory 0x001328D0u
#define SEAM_nn_fs_FileManagerTryRenameFile 0x004AC7D0u
#define SEAM_nn_fs_DeleteArchiveFilePath 0x001288B8u
#define SEAM_ExternalFileLevelStorage_readLevelDataFromFile 0x004738A8u
#define SEAM_ExternalFileLevelStorage_read_fileVersionHook 0x00473AF8u
#define SEAM_ExternalFileLevelStorage_read_fileVersionResume 0x00473B00u
#define SEAM_ExternalFileLevelStorage_saveLevelData 0x0047353Cu
#define SEAM_ExternalFileLevelStorage_writeLevelDat 0x00473708u
#define SEAM_LevelMetadata_lock 0x00B16DE0u
#define SEAM_FileManager_getOperationState 0x0018A8D0u
#define SEAM_FileManager_readDirectoryEntries_openCall 0x0018ABD8u /* bl tryInitializeFileInputStream */
#define SEAM_FileManager_readDirectoryEntries_sizeCall 0x0018AC04u /* bl tryGetFileInputStreamSize */
#define SEAM_FileManager_singleton 0x00A30CCCu
#define SEAM_FileManager_resolvePathAlias 0x00126200u
#define SEAM_LevelChunk_serializeStorageRecord 0x0041A7FCu
#define SEAM_LevelData_readLegacy 0x0067CCE8u /* legacy LevelData parser */
#define SEAM_RakNet_BitStream_readBits 0x0061D690u
#define SEAM_RakNet_BitStream_isNetworkOrderInternal 0x0061D0F0u
#define SEAM_RakNet_BitStream_reverseBytes 0x0061CB88u
#define SEAM_LevelLoader_checkLevelCompatibility 0x00192A78u
#define SEAM_ExternalFileLevelStorageSource_getLevelListByMap 0x004CBBF8u
#define SEAM_FileManager_allocateFileStreamFromPath 0x00119B50u
#define SEAM_File_getPathSize 0x0055B4B8u
#define SEAM_FixedSlotStorage_writeSaveMarker 0x00319A08u
#define SEAM_nn_fs_TryGetSize 0x0011B0C0u
#define SEAM_ResourceFile_open 0x0010C86Cu
#define SEAM_ResourceFile_read 0x0010C958u
#define SEAM_ResourceFile_getSize 0x0010C9D8u
#define SEAM_ResourceFile_close 0x0010C9A4u
#define SEAM_ResourceFile_constructor 0x0010CA24u
#define SEAM_ResourceFile_destructor 0x0010CA5Cu
#define SEAM_ResourceRead_dispatch 0x0065FA5Cu
#define SEAM_default_resource_handle 0x00B3EB10u
#define SEAM_LevelSummary_copy 0x001D9230u
#define SEAM_LevelSummary_dtor 0x001D92C0u
#define SEAM_vector_LevelSummary_insertAux 0x008ED778u
#define SEAM_File_exists 0x0011D5A4u

#define SEAM_MinecraftCommands_ctor 0x00363C90u
#define SEAM_CommandParser_getCommandName 0x006BDE2Cu
#define SEAM_ColorFormat_fromString 0x0017F570u
#define SEAM_Minecraft_setupServerCommands 0x006816E8u
#define SEAM_ClientNetworkHandler_handleAvailableCommands 0x00335F34u
#define SEAM_AvailableCommandsPacket_handle 0x00709CB8u
#define SEAM_CommandParser_isValidSlashCommand 0x006BDFD4u
#define SEAM_CommandParser_originHasPermissions 0x006BE0F4u
#define SEAM_CommandParser_getCommandJson 0x00208C00u
#define SEAM_CommandParser_getArgumentStartPosition 0x006BE304u
#define SEAM_CommandParser_scopeOverloads 0x006BDA54u
#define SEAM_CommandParser_getCommand 0x006BCF50u
#define SEAM_CommandParser_getStringEnumValues 0x006BDFE4u
#define SEAM_CommandParser_extractInputs 0x006BD0B4u
#define SEAM_Command_getCommandOverload 0x00629D50u
#define SEAM_CommandPayload_validate 0x003EE200u
#define SEAM_CommandOverload_getCallback 0x006D22ACu
#define SEAM_MinecraftCommands_validatePermissions 0x006ECADCu
#define SEAM_MinecraftCommands_scheduleExecution 0x0038EDB8u
#define SEAM_MinecraftCommands_executeCommand 0x00362FBCu
#define SEAM_CommandPayloadParser_parseParameters 0x003ED7BCu
#define SEAM_CommandParser_registerStringEnum 0x00208798u
#define SEAM_CommandParser_commandMapOffset 0x1Cu
#define SEAM_CommandParser_commandHeaderOffset 0x2Cu
#define SEAM_CommandParser_commandCountOffset 0x30u
#define SEAM_CommandParser_commandNameMapAllocatorOffset 0x38u
#define SEAM_CommandParser_commandNameMapHeaderOffset 0x48u
#define SEAM_CommandParser_commandNameMapCountOffset 0x4Cu
#define SEAM_CommandMap_cloneSubtree 0x0087104Cu
#define SEAM_CommandNameMap_cloneSubtree 0x0086806Cu
#define SEAM_CommandPropertyBag_jsonOffset 0x08u /* PropertyBag inline Json::Value */
#define SEAM_CommandTarget_serializeToken 0x0020A248u
#define SEAM_CommandTarget_fromPropertyBag 0x0020B2D8u
#define SEAM_CommandTarget_parseProperty 0x0020BCFCu
#define SEAM_CommandTarget_getMatchCount 0x00209F18u
#define SEAM_CommandTarget_begin 0x0020BCD0u
#define SEAM_CommandTarget_end 0x0020BCC4u
#define SEAM_CommandTarget_Iterator_dereference 0x0020CB68u
#define SEAM_CommandTarget_Iterator_increment 0x0020CBB0u
#define SEAM_CommandTarget_Iterator_notEqual 0x006BE458u
#define SEAM_CommandTarget_resolve 0x0020C118u
#define SEAM_CommandTarget_resolve_missingSourceBranch 0x0020C2C0u
#define SEAM_CommandTarget_resolve_dimensionLoad 0x0020C2C4u
#define SEAM_CommandTarget_resolve_dimensionCopy 0x0020C2C8u
#define SEAM_CommandTarget_resolve_dimensionPadding 0x0020C2CCu
#define SEAM_CommandTarget_resolve_dimensionMap 0x0020C2D0u
#define SEAM_CommandTarget_resolve_finishEmpty 0x0020C368u
#define SEAM_CommandTargetTypeMap_cloneSubtree 0x0087ACF4u
#define SEAM_CommandTestResults_vectorDtor 0x008FC0A0u
#define SEAM_IntellisenseOverload_vectorDtor 0x008FC17Cu
#define SEAM_Json_Value_lookupGstd 0x0071D368u
#define SEAM_Json_Value_asInt 0x0071CB5Cu
#define SEAM_Json_Value_asInt64 0x0071C33Cu
#define SEAM_Json_Value_asBool 0x0071CC40u
#define SEAM_Json_Value_asDouble 0x0071CF28u
#define SEAM_Json_Value_isDouble 0x0071D054u
#define SEAM_Json_Value_isBool 0x0071CDC8u
#define SEAM_Json_Value_isIntegral 0x0071C318u
#define SEAM_Json_Value_isNull 0x0071CDDCu
#define SEAM_Json_Value_isInt 0x0071CC30u
#define SEAM_Json_Value_isUInt 0x0071CDF0u
#define SEAM_Json_Value_isString 0x0071D0C4u
#define SEAM_Json_Value_isEmpty 0x0071CBFCu
#define SEAM_Json_Value_isObjectIncludingNull 0x0071D0ACu
#define SEAM_Json_Value_isArrayOrNull 0x0071CF0Cu
#define SEAM_Json_Value_size 0x0071CA7Cu
#define SEAM_Json_Value_getMemberNames 0x0071C428u
#define SEAM_Json_Value_indexByUint 0x0071D4A0u
#define SEAM_Tag_constructByType 0x0057C000u /* Json::Value null constructor */
#define SEAM_Tag_copyByType 0x0057C250u
#define SEAM_Json_Value_objectMemberCString 0x0057BA8Cu /* Json::Value::operator[](char const*) */
#define SEAM_Json_Value_append 0x0057BCDCu
#define SEAM_Json_Value_stdStringCtor 0x0057C49Cu
#define SEAM_Json_Value_asString 0x0071CFC0u
#define SEAM_Json_Value_boolCtor 0x0057C504u
#define SEAM_Json_Value_doubleCtor 0x0057C51Cu
#define SEAM_Json_Value_intCtor 0x0057C53Cu
#define SEAM_Json_Value_int64Ctor 0x0057C570u
#define SEAM_Tag_destructByType 0x0057C5A0u
#define SEAM_Json_Value_assign 0x0057C6D4u /* Json::Value assignment */
#define SEAM_Json_StyledStreamWriter_writeToString 0x0071C8F0u
#define SEAM_Json_FastWriter_construct 0x00579804u
#define SEAM_Json_FastWriter_write 0x00579784u
#define SEAM_Automation_MessageHeader_serialize 0x006901ECu
#define SEAM_Automation_Response_commandResponse 0x0014E414u
#define SEAM_Automation_Response_commandResponseStatus 0x0014E4F4u
#define SEAM_Json_Value_getOrCreate 0x0057C754u /* Json::Value object member */
#define SEAM_CommandResult_success 0x00A35A0Au
#define SEAM_CommandResult_olderVersion 0x00A35A1Au
#define SEAM_CommandResult_stepDone 0x00A35A0Eu
#define SEAM_CommandResult_executionIncomplete 0x00A35A12u
#define SEAM_CommandResult_requestInitiated 0x00A35A16u
#define SEAM_CommandOutputSender_vtable 0x009BB9C4u
#define SEAM_CommandOutputSender_send 0x003B7AACu
#define SEAM_CommandOutputSender_sendOverWebsocket 0x003B7014u
#define SEAM_CommandStringErrorFormatter_ctor 0x004959A4u
#define SEAM_CommandStringErrorFormatter_format 0x0070FB08u
#define SEAM_Util_splitString 0x005808D8u
#define SEAM_CommandResult_executionFail 0x00A359FAu
#define SEAM_CommandResult_allTargetsWillFail 0x00A35A02u
#define SEAM_CommandResult_failWithoutFailMessage 0x00A35A06u
#define SEAM_CommandResult_invalidContext 0x00A359CAu
#define SEAM_CommandResult_malformedRequest 0x00A359E6u
#define SEAM_CommandResult_automationVersionMismatch 0x00A359EAu
#define SEAM_CommandResult_tooManyPendingRequests 0x00A359EEu
#define SEAM_CommandResult_invalidVersion 0x00A359EAu
#define SEAM_CommandResult_notFound 0x00A359BAu
#define SEAM_CommandResult_permission 0x00A359BEu
#define SEAM_CommandResult_syntax 0x00A359C6u
#define SEAM_CommandResult_communications 0x00A359D6u
#define SEAM_CommandResult_chatMuted 0x00A359DEu
#define SEAM_CommandResult_global SEAM_CommandResult_notFound
#define SEAM_TagResourceReader_constructor 0x0057F0E0u
#define SEAM_TagResourceReader_destructor 0x0057F1A0u
#define SEAM_TagResourceReader_parse 0x0057E080u

#define SEAM_LoginPacket_write 0x006A6A38u
#define SEAM_BinaryStream_writeString 0x001BC29Cu
#define SEAM_BinaryStream_writeByte 0x001BC7DCu
#define SEAM_BinaryStream_writeSignedBigEndianInt 0x001BC70Cu
#define SEAM_BinaryStream_writeBool 0x001BC824u
#define SEAM_WebToken_create 0x006655E0u

#define SEAM_CompoundTag_ctor 0x00182464u
#define SEAM_CompoundTag_getInt 0x006A1038u
#define SEAM_CompoundTag_contains 0x006A10E0u
#define SEAM_CompoundTag_dtor 0x00182644u
#define SEAM_CompoundTag_putShort 0x001820B4u
#define SEAM_CompoundTag_getShort 0x006A11E0u
#define SEAM_CompoundTag_getList 0x006A0C30u
#define SEAM_CompoundTag_putList 0x00181A30u
#define SEAM_ListTag_constructor 0x0062F070u
#define SEAM_ListTag_appendTag 0x0062EDE8u
#define SEAM_ListTag_size 0x0072BC20u
#define SEAM_ListTag_getCompound 0x0072BAC8u

#define SEAM_Level_getTime 0x0073F3B8u
#define SEAM_Level_setTime 0x005CE60Cu
#define SEAM_Level_destroyBlock 0x005C5CBCu
#define SEAM_Level_getDifficulty 0x0073F30Cu
#define SEAM_Level_setDifficultyVtableOffset 0x54 /* packet handlers dispatch here */
#define SEAM_MinecraftGame_getOptions 0x00225EC4u
#define SEAM_Options_getFloat 0x00630718u
#define SEAM_Options_getInt 0x0062FCDCu
#define SEAM_Options_initialize 0x006307D4u
#define SEAM_Options_loadFromOptionMap 0x00632CB8u
#define SEAM_Options_saveToOptionFile 0x00634774u
#define SEAM_Options_assignSkinName 0x00635410u
#define SEAM_Options_markDirty 0x00632CACu
#define SEAM_Options_readPropertiesCall 0x00632CD0u
#define SEAM_FileManager_readWrapped 0x001E0144u
#define SEAM_Options_renderDistance 0x00A31C6Cu
#define SEAM_Options_renderDistanceLimits 0x00AC1C60u /* native int vector used by the options-file loader */
#define SEAM_LevelRendererCamera_preRenderUpdate 0x003C5A0Cu
#define SEAM_LevelRendererCamera_minimumViewDistance 0x00A35100u
#define SEAM_LevelRendererCamera_viewDistanceFloorHook 0x003C5C6Cu /* movcc: raise to the minimum */
#define SEAM_LevelRendererCamera_viewDistanceFloorResume 0x003C5C74u
#define SEAM_LevelRendererCamera_viewDistanceLimitPointer 0x00A3510Cu
#define SEAM_LevelRendererCamera_recalculateThresholdsCall \
    0x003C5C8Cu /* BL recalculateRenderDistanceThresholds(camera) */
#define SEAM_LevelRendererCamera_recalculateThresholds 0x003C7E7Cu
#define SEAM_RenderContext3DS_worldDepthRadiusHook 0x004FA968u
#define SEAM_RenderContext3DS_worldDepthRadiusResume 0x004FA970u
#define SEAM_LevelRendererPlayer_preRenderUpdateCall 0x003CCD34u
#define SEAM_Options_setInt 0x00632AECu
#define SEAM_Options_difficulty 0x00A31C8Cu     /* difficulty descriptor used by world settings */
#define SEAM_Options_difficultyValueOffset 0x9C /* Options integer selected by that descriptor */
#define SEAM_Level_getGameRules 0x0067CB58u     /* returns Level+0x90 */
#define SEAM_Level_getDimension 0x00720854u
#define SEAM_Dimension_overworldTemplate 0x009B07A0u /* OverWorld template data */
#define SEAM_Dimension_init 0x0066D6CCu
#define SEAM_CreateWorldScreen_buildSizeChoicesCall 0x003F7480u
#define SEAM_CreateWorldScreen_setSize 0x003F6BD4u
#define SEAM_CreateWorldScreen_sizeDtor 0x003F781Cu
#define SEAM_Dimension_getTimeOfDay 0x00739584u /* Benedict core calls the native time-of-day virtual */
#define SEAM_NormalDimension_translatePosAcrossDimension 0x006D7968u
#define SEAM_BiomeRegistryBase 0x00B0F000u              /* core reads registry context/template at +0x8F4/+0x8F8 */
#define SEAM_BiomePointerTable 0x00B0F8F0u              /* pointer table indexed by registered biome ID */
#define SEAM_Player_dimensionChangeDispatch 0x00195F90u /* vtable target called as (player, dimensionId) */
#define SEAM_ServerPlayer_dimensionChangeDispatch 0x001E63A8u /* override called as (player, dimensionId) */
#define SEAM_Level_getLevelStorage 0x005C85D8u
#define SEAM_Level_hasLevelStorage 0x00720EE0u
#define SEAM_Level_forEachPlayer 0x005C6B6Cu
#define SEAM_ServerNetworkHandler_updateServerAnnouncement 0x003FF384u
#define SEAM_NetworkHandler_getPeerForUser 0x00272FD8u
#define SEAM_RakNetNetworkPeer_getNetworkStatus 0x0028773Cu
#define SEAM_Level_getPlayerColor 0x00720CACu
#define SEAM_Color_toARGB 0x0072018Cu
#define SEAM_formatUuidToStdString 0x007180B0u
#define SEAM_Level_packetSenderOffset 0x244u
#define SEAM_Level_isClientSide 0x00720908u
#define SEAM_Level_getMinecraftCommands 0x001A8C78u
#define SEAM_StructureManager_preloadStep 0x00492FA0u /* native 74-template task, completion at 0x00493028 */
#define SEAM_SharedOwner_isAlive 0x00119D4Cu          /* native weak-owner validity predicate */
#define SEAM_Level_broadcastLevelEvent 0x005C9F48u    /* (level, eventId, ctx, param, flags) */
#define SEAM_Dimension_chunkSourceOffset 0xCC
#define SEAM_Dimension_init_worldLimitHook 0x0066D9B8u
#define SEAM_Dimension_init_worldLimitResume 0x0066D9C0u
#define SEAM_Dimension_init_blockSourceResume 0x0066DA4Cu
#define SEAM_BlockSource_fetchAABBs_worldBorderHook 0x001784C0u
#define SEAM_BlockSource_fetchAABBs_worldBorderResume 0x001784C8u
#define SEAM_BlockSource_fetchAABBs_return 0x001788F4u
#define SEAM_Dimension_weatherOffset 0xD0
#define SEAM_Weather_constructor 0x00649698u
#define SEAM_Weather_tick 0x006489B8u
#define SEAM_Level_liveRainLevel 0x130      /* Level+0x130 f32 */
#define SEAM_Level_liveRainTime 0x134       /* Level+0x134 i32 */
#define SEAM_Level_liveLightningLevel 0x138 /* Level+0x138 f32 */
#define SEAM_Level_liveLightningTime 0x13C  /* Level+0x13C i32 */

#define SEAM_GameRules_getBool 0x0073D1F8u
/* map<gstd::string, T>::find(result, map, name) */
#define SEAM_GameRuleMap_find 0x0084C224u
#define SEAM_AttributeMap_find 0x008436A4u
#define SEAM_PlayerChunkSource_getExistingChunk 0x002C0FC8u
#define SEAM_GameRule_getBool 0x00732FA4u
#define SEAM_GameRule_setBool 0x006511E8u
#define SEAM_GameRule_setInt 0x00651184u
#define SEAM_GameRule_setFloat 0x0065124Cu
#define SEAM_GameRules_map_offset 0x90   /* Level+0x90 = inline GameRules */
#define SEAM_Gamerule_header_offset 0x10 /* rules+0x10 = rb-tree header ptr */
#define SEAM_Gamerule_type_offset 0x02   /* rule+0x02 = type byte */
#define SEAM_Gamerule_value_offset 0x04

#define SEAM_BlockSource_setBlockAndDataIdData 0x00176AC0u
#define SEAM_BlockSource_getBlockId 0x00174648u
#define SEAM_BlockSource_getBlockIdAndData 0x00176778u
#define SEAM_BlockSource_getBiome 0x0017AA38u
#define SEAM_BlockSource_getBlockEntity 0x001762A8u /* (BlockSource, BlockPos) */
#define SEAM_BlockSource_getAboveTopSolidBlock 0x00178C88u
#define SEAM_BlockSource_getDimensionId 0x0069DF64u
#define SEAM_BlockSource_getDimension 0x0069DE2Cu
#define SEAM_BlockSource_getLevel 0x0069DF9Cu
#define SEAM_BlockSource_getLevelChunkFromBlockPos 0x00174964u
#define SEAM_BlockSource_hasBlock 0x0017ABC4u
#define SEAM_BlockSource_hasChunksAt 0x00175314u
#define SEAM_BlockSource_isEmptyBlock 0x0017AF9Cu
#define SEAM_BlockSource_updateNeighborsAt 0x00177C24u
#define SEAM_BlockSource_getTopRainBlockPos 0x00177EF0u
#define SEAM_BlockSource_getMaterialXYZ 0x001751A4u
#define SEAM_BlockSource_isAirAtPosition 0x00175828u
#define SEAM_BlockSource_getMaterial 0x0017A8C4u
#define SEAM_BlockSource_hasBorderBlocks 0x00175828u
#define SEAM_BlockSource_containsAnyLiquid 0x00175850u
#define SEAM_Block_hasProperty 0x0071DF24u
#define SEAM_Block_solidById 0x00B10020u
#define SEAM_SkullBlockEntity_setSkullType 0x00343BACu
#define SEAM_SkullBlockEntity_rotationOffset 0x64u
#define SEAM_Material_isType 0x00733778u
#define SEAM_BlockEntity_isType 0x00173EC8u /* entity type field +0x4C */
#define SEAM_BlockEntity_setChanged 0x00172FB0u
#define SEAM_ChunkSource_getFeatureId 0x0017C654u
#define SEAM_ChunkSource_findNearestFeature 0x0017E898u
#define SEAM_StructureFeature_findInCells 0x003452ACu /* out from the start in rings of cells, stack args: spacing.. */
#define SEAM_Level_setupPlayerMaps 0x005C5E44u        /* (level, player), once while entering a world */
#define SEAM_World_chunksWide 0x00A35058u
#define SEAM_World_chunksDeep 0x00A3505Cu
#define SEAM_World_centerChunk 0x00A35060u /* x, z */
#define SEAM_ChunkPos_ctorBlockPos 0x0064CA6Cu
#define SEAM_GetLevelChunk 0x0017AB3Cu
#define SEAM_LightTexture_getColorForUV 0x001D9440u
#define SEAM_Light_minLight 0x00A34726u
#define SEAM_Particle_getLightColor 0x0065CD68u
#define SEAM_Particle_move 0x0065D278u
#define SEAM_Particle_generateVertexOffsets 0x0065D124u
#define SEAM_ChunkBlockPos_ctorBlockPos 0x00206DD8u
#define SEAM_Block_lookupByName 0x005BD34Cu
#define SEAM_BlockRegistry_byNumericId 0x00B10520u
#define SEAM_ItemRegistry_byNameHash 0x00B0D728u
#define SEAM_ItemInstance_getDisplayName 0x006B2A34u
#define SEAM_ItemRegistry_byNumericId 0x00B0CEF0u
#define SEAM_EggCoreRegionSetNative 0x00176B24u /* target stored at relocated egg_core word 0x0600A6D8 */
#define SEAM_SubChunk_idOffset 4096             /* metadata starts after IDs */
#define SEAM_Level_difficultyOffset 0x154       /* Level+0x154 i32 */

#define SEAM_ItemInstance_itemCountAuxCtor 0x001D2510u
#define SEAM_ItemInstance_idCountAuxCtor 0x001D2894u
#define SEAM_ItemInstance_dtor 0x001D295Cu
#define SEAM_ItemRenderer_getInstance 0x001D2E04u
#define SEAM_ItemRenderer_renderGuiItemNew 0x001D2F28u
#define SEAM_BlockGraphics_byId 0x00AC2AC4u
#define SEAM_BlockTessellator_textureRotationEnabled 0x00A350FCu
#define SEAM_BlockOccluder_occludes 0x006BB090u
#define SEAM_CactusTessellator_bottomOccludesCall 0x002FC58Cu
#define SEAM_CactusTessellator_topOccludesCall 0x002FC5A0u
#define SEAM_BlockOccluder_initializeFaceMask 0x0020337Cu /* out, cache, block, pos, shape, faces, skipOcclusion */
#define SEAM_BlockOccluder_allFaces 0x00A33BACu           /* face list tessellateStandardBlock passes */
#define SEAM_BlockOccluder_defaultFaceFlags 0x000408E2u   /* Block+0x14 flags that leave evaluateFace's default test */
#define SEAM_BlockRegionCache_getBlock 0x00408FA0u        /* cache, pos -> Block*, resolving the cell once */
#define SEAM_BlockRegionCache_getBlockData 0x00408F28u    /* cache, pos -> data nibble, resolving the cell once */
#define SEAM_Block_isUnitCubeOccluder 0x0020147Cu         /* Block* -> full-cube graphics shape in an opaque layer */
#define SEAM_Block_isOpaque 0x0071FCECu                   /* Block* -> blockOpaqueById[id] */
#define SEAM_Block_glass 0x00A3477Cu
#define SEAM_Block_stainedGlass 0x00A34A70u
#define SEAM_Block_carpet 0x00A349E4u
/* BlockOccluder::_shouldOccludeLeaves(face, AABB, pos) and the helpers 1.2.13 calls from it */
#define SEAM_BlockOccluder_shouldOccludeLeaves 0x00202FBCu
#define SEAM_BlockOccluder_evaluateFace 0x00202B28u /* mask, block, pos, AABB, face: sets the face's bit */
#define SEAM_BlockOccluder_isFaceHiddenByNeighborMaterial 0x00203174u /* mask, face, AABB, pos */
#define SEAM_Block_slime 0x00A349D4u
/* natural spawning (1.1.5 Spawner): tick(Player&), _updateBaseTypeCount(Player&), _spawnMobCluster */
#define SEAM_Dimension_surfaceWaterMobDensity 0x0066EFFCu
#define SEAM_MobFactory_tick 0x00644C80u
#define SEAM_MobFactory_isCategoryAtCap 0x002135C4u
#define SEAM_MobFactory_countNearbyMobs 0x00643F90u
#define SEAM_MobFactory_spawnMobsNearPlayer 0x006438CCu
#define SEAM_MobFactory_spawnMobsNearPlayer_findGroundCall 0x00643990u
#define SEAM_MobFactory_canSpawnAtPosition_nearestPlayerCall 0x00643E28u
#define SEAM_Entity_distanceToVectorSquared 0x00723AE0u
#define SEAM_Material_isSolidForPlacement 0x00733764u
#define SEAM_Mob_tickAiAndControls_targetGoalsCall 0x004E6710u /* BL GoalSelector::tick(mob + 0x10A4) */
#define SEAM_Mob_tickAiAndControls_goalsCall 0x004E671Cu       /* BL GoalSelector::tick(mob + 0x1098) */
#define SEAM_GoalSelector_tick 0x001C9B24u
#define SEAM_LevelChunk_tick_randomTicksCall 0x0015B9C4u /* BL tickWeatherAndRandomBlocks(chunk, player) */
#define SEAM_LevelChunk_tickWeatherAndRandomBlocks 0x001565ECu
#define SEAM_Block_flowingWater 0x00A3474Cu
#define SEAM_BlockOccluder_liquidTopNeighbors 0x0091ACB0u /* { {const int *faces, count} *paths, path count } */
#define SEAM_BlockOccluder_shouldRenderFace 0x002028E8u   /* occluder, neighbor pos, face, AABB */
#define SEAM_Block_translucencyById 0x00B10120u           /* float per block id */
#define SEAM_SlabBlock_isBottomSlab 0x00689F04u           /* data -> !top_slot_bit */
#define SEAM_TopSnowBlock_layerCountFromData 0x001F2614u  /* data -> height + 1 */
#define SEAM_Block_invisibleBedrock 0x00A348A8u
#define SEAM_Block_stoneSlab 0x00A347E0u
#define SEAM_Block_woodenSlab 0x00A349C4u
#define SEAM_Block_snow 0x00A3486Cu
#define SEAM_Block_topSnow 0x00A34864u
#define SEAM_BlockTessellator_invalidateRegionCache 0x00408E40u
#define SEAM_RenderChunkBuilder_invalidateRegionCacheCall 0x003A5DC0u /* per-layer reset in tessellateRenderLayers */
#define SEAM_BlockShape_rendersInGui3D 0x0030AC18u
#define SEAM_ItemInstance_init 0x001D1A10u
#define SEAM_ItemInstance_isNull 0x006B2954u
#define SEAM_ItemInstance_isArmor 0x006B15A0u
#define SEAM_ItemInstance_getSlotForItem 0x00666244u
#define SEAM_ItemInstance_getId 0x006B2924u
#define SEAM_ItemInstance_getMaxStackSize 0x006B1DA0u
#define SEAM_ItemInstance_canStackWith 0x006B1640u
#define SEAM_ItemInstance_setStackSize 0x001D0D34u
#define SEAM_ItemInstance_set 0x001D179Cu
#define SEAM_FillingContainer_dropSlot_countHook 0x00318514u
#define SEAM_FillingContainer_dropSlot_emit 0x0031851Cu
#define SEAM_FillingContainer_dropSlot_remove 0x003185B4u
#define SEAM_ItemInstance_isStackable 0x006B1640u
#define SEAM_Item_allowOffhandOffset 0x2Au /* Item +0x2A. target registration stores and framework layout agree */
#define SEAM_FillingContainer_addItem 0x00317650u /* vfunc +0x68 insertion/stacking */
#define SEAM_SkullItem_vtable 0x009D6F24u
#define SEAM_BucketItem_vtable 0x009951B8u
#define SEAM_BoatItem_vtable 0x009CF644u
#define SEAM_ArrowItem_vtable 0x009D2BC0u
#define SEAM_SpongeBlock_vtable 0x0099E7C8u
#define SEAM_ConcreteBlock_vtable 0x009A3CECu
#define SEAM_ConcretePowderBlock_vtable 0x009BBA60u
#define SEAM_GlazedTerracottaBlock_vtable 0x009C0738u
#define SEAM_StoneSlabBlock_vtable 0x009AD178u
#define SEAM_WoodSlabBlock_vtable 0x009A8758u
#define SEAM_PotionItem_isValidAuxValue 0x00697ED8u
#define SEAM_Item_potion 0x00A341F4u
#define SEAM_FillingContainer_clearInventory 0x00317310u
#define SEAM_FillingContainer_subItem 0x00316FF8u
#define SEAM_PlayerInventoryProxy_getInventory 0x003170DCu
#define SEAM_PlayerInventoryProxy_getItem 0x00703998u
#define SEAM_PlayerInventoryProxy_getSelectedContainer 0x00703790u
#define SEAM_PlayerInventoryProxy_setSelectedItem 0x003F90DCu
#define SEAM_PlayerInventoryProxy_selectedSlot_offset 0x08
#define SEAM_Player_getSupplies 0x00726090u
#define SEAM_Player_setMainhandItem 0x003F90CCu
#define SEAM_Mob_setItemSlot 0x004E3D08u
#define SEAM_Mob_setArmorSlot 0x004EDA54u
#define SEAM_Mob_setOffhandItem 0x004E6054u
#define SEAM_FillingContainer_getItem 0x006E0634u
#define SEAM_FillingContainer_getNextEmptySlot 0x00317554u
#define SEAM_FillingContainer_getLinkedSlot 0x006E0030u /* (container, logical slot) */
#define SEAM_FillingContainer_getLinkedSlotsCount 0x006E03ECu
#define SEAM_FillingContainer_linkSlot 0x00318698u /* (container, logical, physical) */
#define SEAM_ItemInstance_isHorseArmorItem 0x006B1F3Cu
#define SEAM_EnchantUtils_applyEnchant 0x001C3134u
#define SEAM_ItemInstance_getEnchants 0x006B25ECu
#define SEAM_ItemEnchants_canEnchant 0x001D018Cu
#define SEAM_BlockPointerVector_append 0x0090113Cu
#define SEAM_Block_ctor 0x005BDA9Cu
#define SEAM_Block_setSolid 0x005BDA4Cu
#define SEAM_BlockNameMap_lowerBound 0x008DEE0Cu
#define SEAM_BlockNameMap_insertNode 0x008DEEE4u
#define SEAM_BlockRegistryBlockVector_pushBackMove 0x009045F0u
#define SEAM_BlockGraphics_createFromJsonEntry 0x00143DDCu
#define SEAM_Item_setIcon 0x00578FC8u
#define SEAM_EggCoreMakePassableBlockVtableCallback \
    0x0073532Cu /* native callback installed by EggCore provider slot 4 */
#define SEAM_BlockRegistry_ownedBlocks                                                                                 \
    0x00B10B3Cu                                     /* registry vector passed to BlockRegistryBlockVector_pushBackMove \
                                                     */
#define SEAM_BlockRegistry_byStringName 0x00B10920u /* registry map used by EggCore */
#define SEAM_EggCoreItemIconGuard \
    0x00A34288u /* guard word tested before EggCore calls Item_setIcon, which object it belongs to is unknown */
#define SEAM_BlockSource_getBlock 0x0017AAD8u    /* Block::mBlocks[getBlockId(region, pos)] */
#define SEAM_BlockSource_getBlockXYZ 0x0017AB00u /* same, position as three ints */
/* BlockTessellator::tessellateInWorld(const Block &, const BlockPos &, uchar data, bool), the TextureUVCoordinateSet
   overload calls it at 0x002EF92C */
#define SEAM_BlockTessellator_tessellateInWorld 0x002EF938u
#define SEAM_BlockTessellator_tessellateEastFace 0x002EAE08u
#define SEAM_BlockTessellator_tessellateWestFace 0x002EB3A8u
#define SEAM_BlockTessellator_tessellateNorthFace 0x002EB948u
#define SEAM_BlockTessellator_tessellateSouthFace 0x002EBEE8u
#define SEAM_BlockTessellator_tessellateTopFace 0x002EC48Cu
#define SEAM_BlockTessellator_tessellateBottomFace 0x002ECB9Cu
#define SEAM_BlockTessellator_buildFaceSprite 0x006DC010u /* BuildWorldBlockFaceSpriteDescriptor */
#define SEAM_BlockTessellator_tessellateLiquidInWorld 0x002FD6ECu
#define SEAM_BlockTessellator_liquidFaceListLiteral 0x002FDBD0u /* literal: faces passed to initializeFaceMask */
#define SEAM_BlockTessellator_getLiquidCornerHeight 0x002ECA40u /* tess, pos, material -> s0 height */
#define SEAM_LiquidBlock_depthFromData 0x00193074u              /* data -> s0 (depth + 1), 0 for data above 7 */
/* Item renderers that draw an ItemInstance as a block when its Block (+0x10) is set, besides renderGuiItemNew, the
   ItemEntity's ItemInstance is at +0xE74, and the mesh cache is keyed by the item's frame id (0x003991A8) */
#define SEAM_ItemRenderer_renderItemEntity 0x001D3CC4u
#define SEAM_ItemRenderer_renderItemEntity_shapeCall 0x001D3E8Cu
#define SEAM_ItemRenderer_renderItemEntity_firstLayerCall 0x001D41CCu
#define SEAM_ItemRenderer_renderItemEntity_secondLayerCall 0x001D41F4u
#define SEAM_ItemInHandRenderer_renderItem 0x00398638u
#define SEAM_ItemInHandRenderer_getOrCreateItemMesh 0x00399348u
#define SEAM_EggCoreBlockSource_removeBlock 0x001753E8u

#define SEAM_EntityClassTree_isInstanceOf 0x002C84D0u /* EntityClassTree bitmask predicate */
#define SEAM_EntityDefinition_InitById 0x0048AF00u
#define SEAM_EntityDefinition_FromEntityId 0x0014C484u
#define SEAM_EntityDefinition_BuildSpawnData 0x0048B3A4u
#define SEAM_Spawn_MobFromDefinition 0x006450A0u
#define SEAM_EntityFactory_Create 0x00213254u
#define SEAM_Entity_setPersistent 0x005EA938u
#define SEAM_MinecraftEvent_construct 0x006273F8u
#define SEAM_MinecraftEvent_copyConstruct 0x00626F88u
#define SEAM_MinecraftEvent_destroy 0x0062797Cu
#define SEAM_MinecraftEvent_addSignedProperty 0x008AF63Cu
#define SEAM_MinecraftEvent_addUnsignedProperty 0x008AF6A8u
#define SEAM_MinecraftEvent_addUnsignedMeasurement 0x008AF780u
#define SEAM_MinecraftEvent_record 0x006256B0u
#define SEAM_MinecraftEventing_fireEventPlayerMessage 0x003666D0u
#define SEAM_EntityFactory_createEntity 0x00212968u
#define SEAM_EntityFactory_createEntityByDefinition 0x004DF64Cu
#define SEAM_Entity_applyDefinitionGroupStack 0x005EE2B8u
#define SEAM_EntityDefinition_buildGroupStack 0x004726DCu /* (result, stack in entity, flag) */
#define SEAM_EntityDefinition_buildGroupRange 0x00472BF0u
#define SEAM_EntityDefinition_initializeResolved 0x00489B64u
#define SEAM_EntityDefinition_getChecked 0x003BB504u
#define SEAM_EntityDefinition_mergeAdded 0x00487F68u
#define SEAM_EntityDefinition_mergeRemoved 0x004891A4u
#define SEAM_Mob_invokeSpawnAction 0x005F2484u
#define SEAM_EntityFactory_creatorMap 0x00B0AC0Cu             /* Benedict Factory-rebuild callback map */
#define SEAM_EntityFactory_creatorMap_getOrInsert 0x0089BB4Cu /* pair<node,bool> result via sret */
#define SEAM_EntityFactory_createCow 0x007D05C8u              /* indexed factory callback */
#define SEAM_CowVtable 0x009C69A0u /* concrete Cow vtable checked by EggCore's entity factory */
#define SEAM_EntityRenderer_constructCowOrMooshroom \
    0x0064CC34u /* renderer extension constructor. param3 selects cow (0) or mooshroom */
#define SEAM_EntityRendererRegistry_global 0x00A3226Cu     /* EggCore renderer-rebuild instance pointer */
#define SEAM_EntityGeometryRegistry_findByHash 0x00219800u /* geometry group + StringUtils hash */
#define SEAM_EntityRenderer_constructLeadMaterialBase \
    0x0019DE60u /* native renderer-base constructor, EggCore inserts the result into the registry itself */
#define SEAM_Level_addEntity 0x005CE734u
#define SEAM_Level_addGlobalEntity 0x005C8358u
#define SEAM_Level_addAutonomousEntity 0x005C9DD8u
#define SEAM_EntityFactory_descriptors 0x0098809Cu
#define SEAM_Enchant_registry 0x00B0C370u
#define SEAM_MobEffect_nameMap 0x00B095A0u
#define SEAM_MobEffectNameMap_lowerBound 0x008DE750u
#define SEAM_EntityTypeFromString 0x0013E4D4u
#define SEAM_EntityType_toString 0x0013A4A8u
#define SEAM_EntityTypeLookupByNameHash \
    0x0013BE58u /* uint32 key pointer -> mapped entity type id, Benedict slot 36 checks hash 0xF059F06A */
#define SEAM_EntityTypeIdMap_find 0x008E336Cu
#define SEAM_EntityTypeTemplateBase 0x009C6998u /* native EntityType allocation template */
#define SEAM_EntityNameHashMap 0x00B0ACB8u      /* Benedict slot-36 lookup/registration map */
#define SEAM_EntityTypeIdMap 0x00B0ABF0u        /* Benedict slot-36 type-ID map */
#define SEAM_EntityFactory_CapacityBypass 0x00A33894u
#define SEAM_Entity_getLevel 0x005F741Cu
#define SEAM_Entity_hurt 0x005F3368u
#define SEAM_Entity_isAlive 0x00724EC8u
#define SEAM_Entity_hasCategory 0x00723678u
#define SEAM_Entity_updateStepDistanceAndSounds 0x005EE518u
#define SEAM_Entity_move_stepSoundCall 0x005F59CCu
#define SEAM_RemotePlayer_aiStep_stepSoundCall 0x001E1770u
#define SEAM_ServerPlayer_aiStep_stepSoundCall 0x001E8A90u
#define SEAM_Entity_synchedDataOffset 0x230u
#define SEAM_DamageSource_ctor 0x00395B8Cu
#define SEAM_EntityDamageSource_ctor 0x00487AA4u
#define SEAM_Entity_getUniqueID 0x00723618u
#define SEAM_Entity_getRuntimeID 0x00723990u
#define SEAM_ProgressScreen_notifyPlayerPause 0x008CCA4Cu
#define SEAM_ServerPlayer_vtable 0x009A20B4u
#define SEAM_Entity_isAutonomous 0x00723A48u
#define SEAM_Entity_isGlobal 0x007252CCu
#define SEAM_Entity_isRemoved 0x00725588u
#define SEAM_Entity_matchesTypeOrCategory 0x002C84D0u
#define SEAM_ItemEntity_onPlayerTouch 0x001554E4u
#define SEAM_ItemEntity_normalTick 0x001550ACu
#define SEAM_Level_fetchEntity 0x00720768u
#define SEAM_Entity_drop 0x005F2F38u
#define SEAM_Entity_uniqueIdHash 0x006EFBD8u
#define SEAM_EntityRegistry_fetch 0x004CF7B4u
#define SEAM_EntityRegistry_add 0x004CFBDCu
#define SEAM_EntityRegistry_insert2 0x004D0350u
#define SEAM_Spawn_defaultDefGroup 0x0098A38Cu /* data */
#define SEAM_MinecraftGame_worldsVector 0x30   /* game+0x30 begin/end/cap */
#define SEAM_MinecraftGame_leaveGame 0x00231454u
#define SEAM_MinecraftGame_startNetworkSession 0x00227874u
#define SEAM_WirelessJoinOperation_constructor 0x0048574Cu
#define SEAM_ScreenChooser_openConnectingProgress 0x0023E70Cu
#define SEAM_World_entityRegistryOffset 0x30
#define SEAM_Entity_posOffset 0x1C0 /* Entity+0x1C0 Vec3 */
#define SEAM_Entity_regionOffset 0x210
#define SEAM_Entity_teleportTo 0x005E9208u
#define SEAM_Entity_teleportVtableOffset 0x64u
#define SEAM_MovePlayerPacket_vtable 0x009B4080u
#define SEAM_Entity_setRot 0x005F6A88u /* (Entity, Vec2 pitch/yaw) */
#define SEAM_Entity_xRotOffset 0x1F0u
#define SEAM_Entity_yRotOffset 0x1F4u
#define SEAM_Entity_packetSenderOffset 0x18EC        /* Entity+0x18EC sender ptr */
#define SEAM_ContainerClosePacket_vtable 0x009BDCE0u  /* as built by LocalPlayer::closeContainer (001978AC) */
#define SEAM_ClientNetworkHandler_handleContainerClosePacket 0x0048FBC0u
#define SEAM_Entity_containerComponentOffset 0xD6C   /* Entity+0xD6C = optional ContainerComponent* */
#define SEAM_ContainerComponent_containerOffset 0x04 /* component +0x04 = FillingContainer* */
#define SEAM_ContainerComponent_ownerOffset 0x08     /* component +0x08 = its Entity* */
#define SEAM_Entity_damageVtableSlot 0x29C           /* vtable slot index for damage */
#define SEAM_Mob_effectVectorBegin 0x1014            /* Mob+0x1014 void** */
#define SEAM_Mob_effectVectorEnd 0x1018              /* Mob+0x1018 void** */
#define SEAM_MobEffectInstance_empty 0x00B09650u
#define SEAM_Mob_onEffectRemovedVtableOffset 0x474u
#define SEAM_MobEffectInstance_ctor 0x0036B9F4u
#define SEAM_MobEffectInstance_operatorNotEqual 0x006EDDECu
#define SEAM_Mob_addEffect 0x004EDD7Cu
#define SEAM_MobEffect_registry 0x00B095CCu
#define SEAM_ClientNetworkHandler_handleMobEffectPacket 0x0048D19Cu
#define SEAM_ClientNetworkHandler_handleEntityLink 0x0048FA14u
#define SEAM_Hud_effectIconLookup 0x00677304u
#define SEAM_Hud_effectIconResume 0x00677324u
#define SEAM_ListTag_loadedCountHook 0x0062EE58u
#define SEAM_ListTag_loadedCountResume 0x0062EE60u
#define SEAM_Mob_updateInvisibilityStatus 0x004EAE74u
#define SEAM_Entity_distanceToVec3 0x00723460u
#define SEAM_Mob_sendInventory 0x00713B00u
#define SEAM_Boat_control 0x0052F87Cu
#define SEAM_Boat_setPaddleState 0x0052EC30u
#define SEAM_Boat_riderVectorOffset 0x324u
#define SEAM_Boat_leftPaddleForceOffset 0xEA4u
#define SEAM_Boat_rightPaddleForceOffset 0xEB8u
#define SEAM_FishingHook_hitCheck 0x0018D58Cu
#define SEAM_SynchedEntityData_getDouble 0x006F2F78u
#define SEAM_SynchedEntityData_find 0x006F2CECu

#define SEAM_Player_getPlayer 0x0025118Cu            /* from MinecraftGame* */
#define SEAM_Player_containerManagerOffset 0x125C /* weak_ptr<ContainerManagerModel>: object, then control block */
#define SEAM_Player_enderChestContainerOffset 0x1910 /* serialized by Player add/readAdditionalSaveData */
#define SEAM_Player_skinInfoOffset 0x1868 /* Player::getSkin (0x006069A8) returns player+0x1868, the SkinInfo */
#define SEAM_Player_setPlayerGameType 0x00601900u
#define SEAM_Player_setRespawnPosition 0x00602328u
#define SEAM_Player_setRespawnDimensionId 0x00603FA4u
#define SEAM_GameMode_toString 0x001C99C0u
#define SEAM_Player_teleportTo 0x005FF364u
#define SEAM_Player_setGameType 0x00601900u
#define SEAM_Player_setGameTypeVtableSlot 0x558u
#define SEAM_Player_readAdditionalSaveData_modeHook 0x006050B0u
#define SEAM_Player_readAdditionalSaveData_modeResume 0x006050B8u
#define SEAM_Player_gameModeOffset 0x196Cu
#define SEAM_Player_setPermissionsLevel 0x00665F38u
#define SEAM_Player_getPermissionsLevel 0x00735690u
#define SEAM_Player_addLevels 0x00607380u
#define SEAM_Player_addExperience 0x005FFB80u
#define SEAM_Player_getMainhandItem 0x003F9044u
#define SEAM_Player_damageVtableSlot 0x29C
#define SEAM_ClientCommandOrigin_ctor 0x003D6330u
#define SEAM_CommandOrigin_fromCommandOriginData 0x00207CE4u
#define SEAM_CommandOriginData_ctor 0x00354F3Cu
#define SEAM_CommandOriginData_copyCtor 0x00354CD4u
#define SEAM_CommandOriginData_dtor 0x00354F58u
#define SEAM_CommandOrigin_baseCtor 0x0020821Cu
#define SEAM_CommandOrigin_vtable 0x009A3C94u
#define SEAM_PlayerCommandOrigin_vtable 0x009BCEA4u
#define SEAM_DevConsoleCommandOrigin_vtable 0x009C3620u
#define SEAM_AutomationPlayerCommandOrigin_vtable 0x009C5AF4u
#define SEAM_InternalCommandOrigin_vtable 0x009C0A3Cu
#define SEAM_VirtualCommandOrigin_vtable 0x009BFB34u
#define SEAM_EntityCommandOrigin_vtable 0x009BC1C8u
#define SEAM_CommandParser_getEnchantmentTypes 0x008CB9E4u
#define SEAM_CommandParser_getCommandNames 0x008CB8C4u
#define SEAM_CommandParser_getGameRuleTypes 0x008CB4B8u
#define SEAM_CommandParser_getEffectTypes 0x008CBE70u
#define SEAM_CommandParser_getItemTypeNames 0x008CBFACu
#define SEAM_CommandParser_getBlockTypeNames 0x008CB16Cu
#define SEAM_CommandParser_getFeatureTypes 0x008CBD80u
#define SEAM_CommandParser_getBlockSlotTypes 0x008CB3E0u
#define SEAM_CommandParser_getEntitySlotTypes 0x008CB44Cu
#define SEAM_RequestCommandExecution 0x006ED3D8u
#define SEAM_HasCommandsEnabled 0x0073F32Cu
#define SEAM_SetCommandsEnabled 0x001A8E14u
#define SEAM_CopyEntityName 0x00724730u
#define SEAM_ClientInstance_getLevel 0x00124DC8u
#define SEAM_ClientInstance_handlePlayerTargetActionInput 0x003E7208u
#define SEAM_ClientInstance_processPlayerTargetInput 0x00251A90u
#define SEAM_LocalPlayer_vtable 0x0099C31Cu
#define SEAM_ClientInstance_getGui 0x00225EACu
#define SEAM_GameEvent_broadcast 0x001A8BB8u
#define SEAM_TitleMessage_clearMessages 0x001F2090u
#define SEAM_Level_levelDataOffset 0x88
#define SEAM_LevelData_achievementsDisabledOffset 0xE6

#define SEAM_game_protocol_version \
    0x0091C4C0u /* writable MC3DS 1.9.19 protocol global. startExternalNetworkWorld compares row+0x18 against it */
#define SEAM_nn_svc_ControlMemory 0x001065ECu
#define SEAM_nn_svc_CreateMemoryBlock 0x00118E40u
#define SEAM_nn_srv_GetServiceHandle 0x004C5B88u
#define SEAM_TextPacket_ctor 0x0016B52Cu
#define SEAM_TextPacket_dtor 0x0016B694u
#define SEAM_LoopbackSend 0x003F4908u
#define SEAM_LoopbackSendBroadcast 0x003F44B8u
#define SEAM_LoopbackPacketSender_sendVtableOffset 0x08u
#define SEAM_MinecraftPackets_createPacket 0x00328798u
#define SEAM_LoopbackPacketSender_sendTo 0x003F46C4u
#define SEAM_TransferPacket_dtor 0x002B9818u
#define SEAM_NetworkHandler_send 0x00273758u
/* CNetworkHandler__dispatchIncomingPackets: r0 packet, r1 its vtable, r2 callback, r4 sender, r7 NetworkHandler */
#define SEAM_NetworkHandler_dispatchIncoming_handleHook 0x00272C9Cu
#define SEAM_NetworkHandler_dispatchIncomingPackets 0x00272BD0u
#define SEAM_NetworkHandler_dispatchIncoming_handleResume 0x00272CA8u
#define SEAM_NetworkHandler_Connection_constructor 0x0027275Cu
#define SEAM_NetworkHandler_getEncryptedPeerForUser 0x002733A8u
#define SEAM_NetworkHandler_onHandshake 0x00273698u
#define SEAM_ClientToServerHandshakePacket_vtable 0x009C5B4Cu
#define SEAM_ClientToServerHandshakePacket_dtor 0x004A7780u
#define SEAM_ResourcePackClientResponsePacket_vtable 0x009C60C8u
#define SEAM_ResourcePackClientResponsePacket_dtor 0x004D15CCu
#define SEAM_ClientNetworkHandler_handleServerToClientHandshakePacket 0x003ED0CCu
#define SEAM_ClientNetworkHandler_handleResourcePacksInfoPacket 0x0022D0F8u
#define SEAM_ClientNetworkHandler_handleResourcePacksStackPacket 0x003EC9A8u
#define SEAM_ClientNetworkHandler_handleStartGamePacket 0x0048D284u
#define SEAM_StartGamePacket_read 0x002DE410u
#define SEAM_CraftingDataPacket_read 0x003906E4u
#define SEAM_ClientNetworkHandler_allowIncomingPacketId 0x003EA238u
#define SEAM_RequestChunkRadiusPacket_vtable 0x009C4498u
#define SEAM_RequestChunkRadiusPacket_dtor 0x0047A114u
#define SEAM_LocalPlayer_requestChunkRadius 0x001971D8u
#define SEAM_BatchedNetworkPeer_setBatching 0x0038A8F4u
#define SEAM_BatchedNetworkPeer_vtable 0x009B934Cu
#define SEAM_CompressedNetworkPeer_setCompression 0x0040A434u
#define SEAM_CompressedNetworkPeer_vtable 0x009BFD78u
#define SEAM_EncryptedNetworkPeer_send 0x003EFDACu
#define SEAM_BatchedNetworkPeer_flush 0x0038AA84u
#define SEAM_BatchedNetworkPeer_receive 0x0038A900u
#define SEAM_ReadOnlyBinaryStream_getVarInt64 0x003F9A58u
#define SEAM_ReadOnlyBinaryStream_readVarInt 0x003FA0CCu
#define SEAM_ReadOnlyBinaryStream_getBool 0x003F9D90u
#define SEAM_ReadOnlyBinaryStream_getFloat 0x003F9DD8u
#define SEAM_ReadOnlyBinaryStream_getUnsignedInt64 0x003F9B5Cu
#define SEAM_ReadOnlyBinaryStream_getUnsignedVarInt 0x003F9BA4u
#define SEAM_ReadOnlyBinaryStream_getString 0x003F9E00u
#define SEAM_GameRules_readVector 0x007E2878u
#define SEAM_GameRules_setRulesFromVector 0x00672B5Cu
#define SEAM_GstdString_dtor 0x002FEBBDu
#define SEAM_GstdString_assign 0x002FFFD0u
#define SEAM_RakNet_SystemAddress_constructorFromString 0x00609D60u
#define SEAM_RakNet_SystemAddress_fromString 0x00609B0Cu
#define SEAM_RakNetSocket2_3DS_initialize 0x0061CA14u
#define SEAM_RakNetSocket2_3DS_send 0x0061CA8Cu
#define SEAM_RakNetSocket2_3DS_receiveFrom 0x00247540u
#define SEAM_RakNetSocket2_3DS_destructorDelete 0x0061CAB8u
#define SEAM_RakNetSocket2_3DS_destructor 0x0061CB0Cu
#define SEAM_NetworkHandler_host 0x00273730u
#define SEAM_NetworkHandler_connect 0x002738F8u
#define SEAM_NetworkHandler_onNewOutgoingConnection 0x00273544u
#define SEAM_ClientNetworkHandler_onConnect 0x00490C70u
#define SEAM_ClientNetworkHandler_onUnableToConnect 0x0048C540u
#define SEAM_NetworkHandler_disconnect 0x0026CD28u
#define SEAM_RakNetInstance_disconnect 0x00286F1Cu
#define SEAM_SelectServerScreen_setupPositions 0x00268BE0u
#define SEAM_SelectServerScreen_dtor 0x0026A320u
#define SEAM_SelectServerScreen_setupScreen 0x00269F44u
#define SEAM_SelectServerScreen_render 0x0026A160u
#define SEAM_ServerListItem_drawPlayerCountCall 0x005D7DDCu
#define SEAM_SelectServerScreen_destructor 0x0026A320u
#define SEAM_SelectServerScreen_appendLabels 0x00269B64u
#define SEAM_SelectServerScreen_rebuild 0x002694F8u
#define SEAM_SelectServerScreen_ownerButtonPressed \
    0x00749340u /* Button-owner thunk: adjusts this by -0x0C before SelectServerScreen dispatch */
#define SEAM_SelectServerScreen_activateSelected 0x00269258u
#define SEAM_ClientInstance_startExternalNetworkWorld 0x00269278u
#define SEAM_SelectServerScreen_joinSoundCall 0x00269298u
#define SEAM_LocalWirelessNetwork_getOrCreate 0x00107A40u
#define SEAM_LocalWirelessNetwork_getAvailabilityFlags 0x00245054u
#define SEAM_LocalWirelessNetwork_start 0x002470F0u
#define SEAM_LocalWirelessNetwork_finalizeIfStateOne 0x00246F9Cu
#define SEAM_LocalWirelessNetwork_pollConnectionStatus 0x0024719Cu
#define SEAM_ScreenChooser_setDisconnectScreen 0x0023D4C0u
#define SEAM_Applet_IsExpectedToReplySleepQuery 0x004C9470u
#define SEAM_Applet_IsExpectedToReplySleepQuery_call 0x002316E0u
#define SEAM_GameSession_destroyClient 0x00681658u
#define SEAM_NetworkIdentifier_copyFromEntity 0x00725F7Cu
#define SEAM_ItemInstance_copyAssign 0x001D2C3Cu
#define SEAM_InventoryActionPacket_dtor 0x0041E4C0u
#define SEAM_MobEquipmentPacket_dtor 0x003A1FF8u
#define SEAM_PlaySoundPacket_dtor 0x002D73CCu
#define SEAM_SetTimePacket_vtable 0x009A7728u
#define SEAM_StopSoundPacket_vtable 0x009B1A00u
#define SEAM_StopSoundPacket_dtor 0x002DF3E4u
#define SEAM_SetTitlePacket_dtor 0x0028C884u

#define SEAM_TextureUVCoordinateSet_copy 0x0048509Cu
#define SEAM_BlockTessellator_interpolateUVs 0x0030ACB4u
#define SEAM_TextureUVCoordinateSet_getInterpolatedU 0x00709544u
#define SEAM_TextureUVCoordinateSet_getInterpolatedV 0x007095D0u
#define SEAM_TextureUVCoordinateSet_defaultVersion 0x0091BA44u
#define SEAM_TextWidth 0x0071AD28u
#define SEAM_DrawText 0x0055BB84u
#define SEAM_FillRect 0x006CFF68u
#define SEAM_GuiComponent_fillFloats 0x006CFEC0u
#define SEAM_GuiComponent_setShaderColor 0x001A9948u
#define SEAM_Tessellator_beginMaxVertices 0x001B1BF0u
#define SEAM_Tessellator_vertexUVFloats 0x001B300Cu
#define SEAM_Tessellator_drawMaterialTexture 0x001B1984u
#define SEAM_Tessellator_selectIndexLayer 0x001B1468u /* files the current layer's face lists, then switches */
#define SEAM_Tessellator_end 0x001B15BCu
#define SEAM_Tessellator_resetAfterDraw 0x001B1EA8u
#define SEAM_Mesh_renderTextured 0x00717658u
#define SEAM_Mesh_renderThreeTextures 0x0071731Cu
#define SEAM_Mesh_renderTwoTextures 0x007174C8u
#define SEAM_GpuBuffer_bind 0x00718634u
#define SEAM_RenderContext_quadIndices 0x004F84CCu /* shared indices for a number of vertices */
#define SEAM_RenderContext_drawIndexed 0x004F57F8u /* (context, primitive, count, first index) */
#define SEAM_ShaderUniform_upload 0x00715CA4u
#define SEAM_WorldConstants_instance 0x00A39A0Cu
#define SEAM_RenderViews_instance 0x00A39A08u
#define SEAM_ShaderDarkenColorGlobal 0x00B2DD54u
#define SEAM_LevelRendererCamera_drawPass 0x003C6758u
#define SEAM_Mesh_render 0x007177C0u
#define SEAM_Tessellator_drawTwoTextures 0x001B1A10u
#define SEAM_Tessellator_drawThreeTextures 0x001B1AA4u
#define SEAM_RenderChunk_mergedLayers 0x0091ADDDu
#define SEAM_GpuCommands_writePointer 0x00A35A50u
#define SEAM_RenderChunk_defaultThirdTexture 0x00AC32BCu
/* Normal-pass MaterialPtr table returned by CRenderChunk__chooseMaterial (006AA788), 12 bytes per render pass */
#define SEAM_RenderChunk_passMaterials 0x00AC3098u
#define SEAM_RenderChunk_fadingInMaterial 0x00AC326Cu /* terrain_fading_in, returned for fading pass 10 */
#define SEAM_CombinerStage_createState 0x004B1C04u
#define SEAM_FoliageCombiner_createCall 0x004FF1D8u
#define SEAM_FoliageCombiner_presets 0x00A36C34u
#define SEAM_CombinerStage_releaseStateIfUnused 0x004B497Cu
#define SEAM_DestructLevelRendererMeshCacheResources 0x0030B4B4u
#define SEAM_CollectAndSortRenderChunkBuildCandidates 0x001D5C50u
#define SEAM_RenderChunk_hasRenderableGeometry 0x006AA9B0u
#define SEAM_IsRenderChunkBuildStateAtMostOne 0x006AAB64u
#define SEAM_ReleaseRenderChunkBuildReference 0x008AF2F4u
#define SEAM_PartitionAndSortRenderChunkBuildCandidates 0x0090CD3Cu
#define SEAM_InsertionSortRenderChunkBuildCandidates 0x0090B0D0u
#define SEAM_Mesh_dtor 0x00509214u
#define SEAM_Mesh_moveConstruct 0x0050913Cu
#define SEAM_Sprite_ctor 0x0055FE08u
#define SEAM_Sprite_render 0x0055FDC4u
#define SEAM_TexturePtr_deref 0x004F0854u
#define SEAM_TextureContainer_isValid 0x00715CE4u
#define SEAM_TextureBase_isCreated 0x00714BB4u     /* MC3DS 1.9.19 texture upload 001B3308 checks GPU creation state */
#define SEAM_Texture_getImageContainer 0x001B340Cu /* MC3DS 1.9.19 NinePatchFactory_ctor image accessor */
#define SEAM_TextureLazyLoad 0x0065FAE4u
#define SEAM_Texture_prepareLazyLoadCall 0x001B3344u
#define SEAM_Texture3DS_createFromContainer 0x004F0214u
#define SEAM_Texture3DS_copyDescription 0x004F39BCu
#define SEAM_Texture3DS_releaseGpuResources 0x004F042Cu
#define SEAM_Texture3DS_toNativeFormat 0x0050470Cu
#define SEAM_GdResource_createTexture2D 0x004B5E9Cu
#define SEAM_GdTextureStage_createTexture2D 0x004B14F0u
#define SEAM_RenderContext_deferTextureDataFree 0x004F9398u
#define SEAM_RenderContext_instance 0x00A39A04u
#define SEAM_RenderContext_getImmediate 0x0012E87Cu
#define SEAM_MaterialPtr_dtor 0x004F153Cu
#define SEAM_NinePatchLayer_setSize 0x0027F0ECu
#define SEAM_NinePatchLayer_draw 0x0027EFE0u
#define SEAM_InventorySlotRenderer_renderHudSlot 0x001ECCF0u
#define SEAM_InventorySlotRenderer_drawSelectedFrameCall 0x001ED038u
#define SEAM_Slider_ctor 0x00621FC0u
#define SEAM_Slider_render 0x00621BECu
#define SEAM_Slider_directionSoundCall 0x006217F8u
#define SEAM_UiTessellator 0x00AC42D8u
#define SEAM_UiNinePatchMaterial 0x00ABFC80u
#define SEAM_UiTexturedAndGlColorMaterial 0x00ABFCBCu
#define SEAM_UiShaderColorGlobal 0x00B2DD40u
#define SEAM_FontShaderColorGlobal 0x00B2DD54u
#define SEAM_UiWhiteColor 0x00B2E4B0u
#define SEAM_BaseSwitchButton_render 0x00190498u
#define SEAM_BaseSwitchButton_confirm 0x001DD3F8u
#define SEAM_BaseSwitchButton_refresh 0x001DD4FCu
#define SEAM_UiBlackColor 0x00B2E4E0u
#define SEAM_RenderDeviceBase_instance 0x00A39A0Cu
#define SEAM_GuiData_uiTexturedMaterialOffset 0x2C8u
#define SEAM_GuiData_iconsTextureOffset 0x2D4u
#define SEAM_MinecraftGame_fontOffset 0x5C
#define SEAM_MinecraftGame_textureManagerOffset 0x58
#define SEAM_MinecraftGame_screenChooserOffset 0x148
#define SEAM_EggCoreGlobalState 0x00B3FE00u          /* 16-word embedded-core reset region */
#define SEAM_EggCoreItemPointerTable 0x00B0CEF0u     /* 512 vanilla item pointers */
#define SEAM_NewOrLoadScreenVtablePrefix 0x009AB388u /* Benedict title-screen clone prefix */
#define SEAM_NewOrLoadScreenVtable 0x009AB390u       /* Benedict title-screen vtable */
#define SEAM_ResourceLocation_ctor 0x0033C630u
#define SEAM_ResourceLoader_loadTexture 0x006E5F38u
#define SEAM_Texture3DS_load3DST 0x00249838u
#define SEAM_TextureDescription_ctor 0x004FA760u          /* out, width, height, format, samples, flag */
#define SEAM_TextureDescription_toStorage 0x004FFCD4u     /* out, description, usage */
#define SEAM_TextureContainer_setImage 0x004FBD38u        /* container, storage description, pixels */
#define SEAM_AppPlatform_singleton 0x0010FFD4u
#define SEAM_GuiButton_ctor 0x005DB924u
#define SEAM_GuiButton_buildBackground 0x005DB4B0u
#define SEAM_BaseButton_isPressed 0x005E6338u
#define SEAM_RenderStateLogicOp_isDstColorUsed 0x0071A9ECu
#define SEAM_ControlAlloc 0x00110E50u
#define SEAM_GuiElement_setSelected 0x001524B8u
#define SEAM_ControlLock 0x00123168u
#define SEAM_ControlUnlock 0x001231A8u
#define SEAM_ControlReference 0x00119C64u
#define SEAM_ControlRelease 0x00119C80u
#define SEAM_std_shared_ptr_ctor_from_ctrl 0x008AF848u
#define SEAM_std_shared_ptr_dtor 0x008AF8A0u
#define SEAM_ScreenChooser_setScreen 0x0023AC6Cu
#define SEAM_LeaveProgressScreen_ctor 0x00321E58u
#define SEAM_LeaveProgressScreen_render 0x00321D78u
#define SEAM_LeaveProgressScreen_dtor 0x00321EE8u
#define SEAM_QuitWithoutSaveScreen_ctor 0x00431714u
#define SEAM_QuitWithoutSaveScreen_dtor 0x00431B68u
#define SEAM_QuitWithoutSaveScreen_topBackgroundCall 0x00430F2Cu
#define SEAM_CommandShared_assign 0x008B1150u
#define SEAM_SharedPush 0x008F9788u
#define SEAM_SharedRelease 0x008B1074u
#define SEAM_HudButtonFactory 0x007E4328u
#define SEAM_HudButtonSkin 0x005D9FA8u
#define SEAM_HudButtonSkin_iconOffsetX 0xB0
#define SEAM_HudButtonSkin_iconOffsetY 0xB4
#define SEAM_MinecraftGame_playSound 0x00230B18u
#define SEAM_SoundSystemFMOD_stopMusic 0x002DDE50u     /* clears channel and music identity */
#define SEAM_SoundSystemFMOD_playMusicCall 0x002DDD78u /* FMOD_System_PlaySound call */
#define SEAM_FMOD_System_PlaySound 0x00544F04u
#define SEAM_FMOD_Channel_SetPaused 0x00545474u
#define SEAM_MinecraftGame_getResourcePackManager 0x006C15ECu
#define SEAM_SoundEngine_play 0x001ADB58u
#define SEAM_MinecraftGame_soundEngineOffset 0xDC
#define SEAM_MinecraftGame_pushScreen 0x00226054u
#define SEAM_MinecraftGame_schedulePopScreen 0x001A82FCu
#define SEAM_AutosaveTimer_restart 0x00111A10u
#define SEAM_AutosaveTimer_startStage 0x0011A030u
#define SEAM_AutosaveTimer_tick 0x002BE118u
#define SEAM_ScreenStack_processPendingRequests 0x001A88D8u
#define SEAM_MinecraftGame_screenStackOffset 0x6Cu   /* MinecraftGame+0x6C ScreenStack*, read by schedulePopScreen */
#define SEAM_MinecraftGame_getClientInstance 0x0022BF04u
#define SEAM_GuiData_clearTitleMessages 0x00252084u
#define SEAM_GuiData_resetTitle 0x001F202Cu
#define SEAM_GuiData_setTitle 0x0062E0ACu
#define SEAM_GuiData_setSubtitle 0x001F2078u
#define SEAM_GuiData_setActionBarMessage 0x0062DC0Cu
#define SEAM_GuiData_setTitleAnimationTimes 0x001F20C4u
#define SEAM_Screen_ctor 0x00621078u
#define SEAM_Screen_render 0x00620E94u
#define SEAM_Screen_updateComponentSelections 0x00620A84u
#define SEAM_Screen_handleMappedButton 0x0061FFD4u /* Screen_unknown82, the button.menu_ok handler */
#define SEAM_GridScreen_updateSelection 0x003DC978u
#define SEAM_GridScreen_updateRowColFromSelection 0x003DCB78u
#define SEAM_ScrollingPaneScreen_handleDirection 0x003DCCFCu
#define SEAM_ClientInstance_getClientInputHandler 0x0012AAD4u
#define SEAM_ClientInputHandler_lookupBinding 0x0012D628u
#define SEAM_MinecraftInputHandler_handleChatAction 0x003E8904u
#define SEAM_InputPlatform_pollControllers 0x00107F30u /* stock HID poll */
#define SEAM_GameController_statusOffset 0x160u        /* stock ExtraPadStatus updated by the HID poll */
#define SEAM_UiButtonClickSoundHash 0x7E943735u
#define SEAM_CreateWorldLabelColorPtr 0x0040BC94u /* data: Color* used by stock option labels */
#define SEAM_UiListDetailColor 0x00B2E4D0u
#define SEAM_GuiComponent_drawString 0x0028B3FCu /* shared integer-position UI text path */
#define SEAM_GuiComponent_drawCenteredString 0x0028B970u
#define SEAM_GuiComponent_drawCenteredAtString 0x0028B8F0u

#define SEAM_InGamePlayScreen_setup 0x006787B8u
#define SEAM_HudText_tick 0x0033EA4Cu
#define SEAM_InGamePlayScreen_vtable 0x009D4718u
#define SEAM_InGamePlayScreen_buttonPressed 0x00677044u
#define SEAM_InGamePlayScreen_render 0x00678FD0u
#define SEAM_InGamePlayScreen_renderTopHud 0x00676F34u
#define SEAM_HudScreen_renderHealthCall 0x00676F6Cu
#define SEAM_HudScreen_renderArmorCall 0x00676F80u
#define SEAM_HudScreen_renderFoodCall 0x00676F94u
#define SEAM_HudScreen_renderAirCall 0x00676FA8u
#define SEAM_HudScreen_renderExperienceCall 0x00676FBCu
#define SEAM_HudScreen_renderMountHealthCall 0x00676FD0u
#define SEAM_HudScreen_renderMountJumpCall 0x00676FE4u
#define SEAM_GuiData_selectTouchedHotbarSlot 0x0062CFC4u
#define SEAM_HudComponent_drawQuads 0x0028B9FCu
#define SEAM_Player_getExperienceLevel 0x00726998u
#define SEAM_InGamePlayScreen_allowsHotbarInput 0x0073D354u
#define SEAM_ClientNetworkHandler_handleTextPacket 0x003EA258u
#define SEAM_GuiData_displayClientMessage 0x0062CBF0u
#define SEAM_GuiData_displayWhisperMessage 0x0062DCE8u
#define SEAM_GuiData_appendMessageEntry 0x0062D788u
#define SEAM_SystemMessagesScreen_pushMessage 0x0011A680u
#define SEAM_CreateWorldScreen_setup 0x003F74F4u
#define SEAM_EditWorldScreen_setup 0x002C7ECCu
#define SEAM_EditWorldScreen_initSummaryNameCall 0x002C7EE8u
#define SEAM_EditWorldScreen_getGameMode 0x002C6E7Cu
#define SEAM_WorldSettingsScreen_flatGameModeSetupLock 0x0040C4ECu
#define SEAM_WorldSettingsScreen_flatGameModeSelectionLock 0x0040BF6Cu
#define SEAM_EditWorldScreen_flatGameModeSelectionLock 0x002C6F94u
#define SEAM_WorldSettingsScreen_buildGameModeChoicesCall 0x0040C46Cu   /* shared setup: keys/count/listener +0x114 */
#define SEAM_WorldSettingsScreen_setupGameModeSelectionCall 0x0040C4D4u /* shared setup's selected-index restore */
#define SEAM_WorldSettingsScreen_restoreGameModeSelectionCall \
    0x0040BF54u /* shared mode setter's selected-index restore */
#define SEAM_EditWorldScreen_saveGameModeSelectionCall \
    0x002C6F7Cu                               /* edit mode setter's selected-index restore before save */
#define SEAM_EditWorldScreen_dtor 0x002C836Cu /* : vtable slot 0, called by deleting dtor */
#define SEAM_CreateWorldScreen_copyTemplateSettings 0x003F680Cu
#define SEAM_CreateWorldScreen_copySettings 0x003F6AB0u
#define SEAM_LevelSettings_copyCtor 0x00223200u
#define SEAM_StoragePaths_getWorldsDirectory 0x006D38D0u /* : storage source read/write path builder */
#define SEAM_gstd_string_operatorPlusString 0x00121538u
#define SEAM_gstd_string_append 0x0011839Cu
#define SEAM_EditWorldScreen_releaseSetupLevelData 0x002C7F74u /* : setup's LevelData dtor call */
#define SEAM_CreateWorldScreen_buttonPressed 0x003F6BE4u
#define SEAM_EditWorldScreen_buttonPressed 0x002C7058u
#define SEAM_CreateWorldScreen_start 0x003F65F0u
#define SEAM_WorldSettingsScreen_render 0x0040D470u
#define SEAM_WorldSettingsScreen_dtor 0x0040D8A0u /* shared create/edit destruction */
#define SEAM_PauseScreen_render 0x001A1920u
#define SEAM_PauseScreen_buttonPressed 0x001A11ACu
#define SEAM_PauseScreen_setupComponents 0x001A12CCu
#define SEAM_PauseScreen_addButton 0x001A0EA0u /* constructs the stock pause skin and registers both vectors */
#define SEAM_AchievementWarningScreen_ctor 0x004966A8u
#define SEAM_AchievementWarningScreen_buttonPressed 0x00495CD4u
#define SEAM_PushAchievementWarning 0x0023EF70u
#define SEAM_PushSavingScreen 0x0023BA6Cu
#define SEAM_ScreenChooser_schedulePopScreen 0x0023C55Cu
#define SEAM_ScreenChooser_pushProgressScreen 0x0023CC30u
#define SEAM_WorldSelection_openExisting 0x0023AEBCu
#define SEAM_FrameworkCallbackTable_getEntry 0x00106670u
#define SEAM_BackGroundWorker_sync 0x00107D6Cu
#define SEAM_MinecraftGame_loadClientResources 0x0022874Cu
#define SEAM_AchievementsScreen_setup 0x00389494u
#define SEAM_AchievementsScreen_render 0x0038954Cu
#define SEAM_ContainerScreen_renderLabels 0x003B0B60u /* shared container title-label pass */

#define SEAM_OptionsScreen_createCategorySprites 0x002353A0u
#define SEAM_OptionsScreen_render 0x00236BECu
#define SEAM_OptionsScreen_buttonPressed 0x00236240u /* COptionsScreen::handleMenuRelease(screen, binding) */
#define SEAM_OptionsScreen_paneOffset 0x94u
#define SEAM_OptionsScreen_ownerButtonPressed 0x00749334u /* OptionsScreen vtable owner callback at +0x1F0 */
#define SEAM_OptionsScreen_categoryAction 0x002362D0u
#define SEAM_OptionsScreen_selectCategory 0x0023464Cu
#define SEAM_OptionsScreen_buildCategoryRow 0x00235EB4u
#define SEAM_OptionsScreen_buildSlider 0x00234D40u
#define SEAM_Slider_updateFromTouch 0x00621A94u
#define SEAM_Slider_usesDirectionalInput 0x006C1154u
#define SEAM_Slider_directionalInputAxisCall 0x006217D0u /* BL MapControllerAxisToSliderDirection: 3 left, 4 right */
#define SEAM_Slider_mapAxisToDirection 0x0019BD38u
#define SEAM_Slider_continuousAxisCall 0x00621904u /* BL LookupButtonStateFloatTableEntry: signed stick X */
#define SEAM_Slider_stickAxis 0x0019BDF8u
#define SEAM_TouchPad_getX 0x0019C02Cu
#define SEAM_TouchPad_getY 0x0019C03Cu
#define SEAM_MinecraftGame_getScreen 0x0012D544u
#define SEAM_OptionsScreen_buildSwitch 0x00234F10u
#define SEAM_OptionsRow_ctor 0x0044E55Cu
#define SEAM_OptionItem_layoutChildren 0x001A046Cu
#define SEAM_OptionItem_render 0x001A08D4u
#define SEAM_OptionItem_getLocalizedName 0x006A8108u
#define SEAM_Screen_renderButtonTips 0x0061EE5Cu
#define SEAM_SwitchButton_buildThumb 0x001DD020u
#define SEAM_Options_brightness 0x00A31D54u
#define SEAM_Options_fov 0x00A31D9Cu
#define SEAM_Options_sensitivity 0x00A31C64u /* OptionsScreen input vector's first slider */
#define SEAM_Options_inGameOffset 0x118
#define SEAM_Options_gameVectorOffset 0x14C
#define SEAM_Options_graphicsVectorOffset 0x164
#define SEAM_Options_viewBobbing 0x00A31C7Cu
#define SEAM_Options_fancyGraphics 0x00A31C94u
#define SEAM_Options_transparentLeaves 0x00A31C9Cu
#define SEAM_Options_fancySkies 0x00A31D2Cu
#define SEAM_Options_hideGui 0x00A31CCCu
#define SEAM_Shared_copyFromParts 0x008AF99Cu
#define SEAM_OptionsVector_push 0x008F8DB4u
#define SEAM_Shared_localDtor 0x008AFA58u
#define SEAM_OptionBuildResult_dtor 0x008B0154u

#define SEAM_ItemInHandRenderer_render 0x0039A87Cu

#define SEAM_ProgressScreen_setup 0x002852E4u
#define SEAM_ProgressScreen_render 0x002856F8u
#define SEAM_ProgressScreen_dtor 0x00285C2Cu
#define SEAM_ProgressScreen_clientReady 0x006C16A8u /* internal predicate used by stock ProgressScreen */
#define SEAM_ProgressScreenTask_constructor 0x004CD178u
#define SEAM_ProgressScreenTask_vtable 0x009C5DD4u
#define SEAM_ProgressScreenTask_getProgressState 0x00712EB0u   /* : int(task) */
#define SEAM_LevelResourceSetup_initialize 0x0047A4A8u         /* : void(context), game payload at +4 */
#define SEAM_MinecraftGame_preloadEntityLootTables 0x00228ED8u /* : void(game), cache stored on the level */
#define SEAM_EntityRenderer_preloadEntityTextures 0x0022B1FCu  /* : void(game), texture-group preload */
#define SEAM_Minecraft_getLevelIfSessionExists 0x00124DD0u
#define SEAM_LootTable_loadFromResources 0x0015D980u
#define SEAM_TextureGroup_getOrLoadTexture 0x004F3C44u
#define SEAM_ManagedTexture3DS_softUnload 0x001B32E8u
#define SEAM_SavingScreen_render 0x001E4204u
#define SEAM_SavingScreen_tick 0x001E40D4u
#define SEAM_Level_saveLevelSavedData 0x005C81C8u
#define SEAM_Level_serializeSavedDataCall 0x005C8268u
#define SEAM_Level_storeMapValueCall 0x005C82A8u /* blx r3 (storage, name, value, r3 function) */
#define SEAM_Level_loadMapValueCall 0x005C5868u  /* blx r3 (result, storage, name, r3 function) */
#define SEAM_WriteCompoundTagEntryPayload 0x004EF5E4u
#define SEAM_Level_flushPendingAndGetLevelStorage 0x005C5C10u
#define SEAM_Level_destructor 0x005D0F68u
#define SEAM_SavingScreen_dtor 0x001E4538u
#define SEAM_SavingScreen_exitAfterSaveOffset 0xA8u
#define SEAM_CubemapBackgroundScreen_render 0x00462D3Cu /* : render(ScreenContext&) */
#define SEAM_CubemapBackgroundScreen_ctor 0x004639A8u
#define SEAM_RakNet_GetTimeMS 0x0061DA30u

#define SEAM_WorldSwitchButton_ctor 0x001DD930u
#define SEAM_TexturePathStateInit 0x004F06F0u
#define SEAM_TexturePtrCopyCtor 0x004F068Cu
#define SEAM_TexturePtrCtor 0x004F0750u
#define SEAM_TexturePtrAssign 0x004F079Cu
#define SEAM_TexturePtrDtor 0x004F0780u
#define SEAM_ContainerAddChild 0x003BF7E4u
#define SEAM_ContainerAddChildShared 0x003BFC94u
#define SEAM_PushRow 0x00908498u
#define SEAM_GuiText_ctor 0x005C3000u
#define SEAM_WorldSwitch_trackResource 0x00ABFD74u /* data: stock switch track ResourceLocation */
#define SEAM_WorldSettingsScreen_rebuildOptionGrid 0x0040B0F0u
#define SEAM_ScrollingPane_adjustContentSize 0x00240924u
#define SEAM_ScrollingPane_updateVerticalScrollIndicator 0x00240DE4u
#define SEAM_ScrollingPane_setScrollT 0x0023FAF0u
#define SEAM_ScrollingPane_snapContentOffsetToBounds 0x002409CCu
#define SEAM_ScrollingPane_advanceAnimation 0x0024148Cu
#define SEAM_ScrollingPane_handleUserInput 0x0024025Cu
#define SEAM_ScrollingPane_handleMouseInput 0x00240710u
#define SEAM_ScrollingPane_renderBatch 0x0023FBA8u
#define SEAM_ScrollingPane_render 0x0023F314u /* direct pane renderer called by ScrollGuiElementContainer_render */
#define SEAM_ScrollGuiElementContainer_scrollPositionChanged \
    0x0074B468u /* +0x60 listener thunk to virtual rebuildLayout */
#define SEAM_ScrollingPane_vtable 0x009A7638u
#define SEAM_ScrollingPane_ctor 0x00241668u /* MC3DS 1.9.19 ctor, 0x2D8 bytes. scale is passed in s0 */
#define SEAM_ScrollingPane_decelerationCallbackHook 0x0024132Cu
#define SEAM_ScrollingPane_decelerationCallbackResume 0x00241334u
#define SEAM_ScrollIndicator_layout \
    0x00689A28u /* MC3DS 1.9.19 stock styled scrollbar geometry. fraction is passed in s0 */
#define SEAM_ScrollIndicator_render 0x006896A0u /* MC3DS 1.9.19 stock scrollbar nine-patches */
#define SEAM_WorldSettingsScreen_refreshGridSelection 0x0042B018u
#define SEAM_WorldSettingsScreen_getGameModeVslot 118
#define SEAM_LevelData_ctor 0x0067D758u /* stock LevelData constructor */
#define SEAM_LevelData_dtor 0x0067D90Cu /* stock edit-world temporary cleanup */
#define SEAM_LevelData_setSpawn 0x0067CFB8u
#define SEAM_LevelData_disableAchievements 0x0067CBC4u
#define SEAM_LevelData_achievementsWillBeDisabledOnLoad 0x0073F374u
#define SEAM_SetSpawnPositionPacket_vtable 0x009C2C70u
#define SEAM_Dimension_broadcastPacketVtableOffset 0xCCu
#define SEAM_LevelData_size 0x128u /* stack object size in EditWorldScreen */
#define SEAM_LevelData_commandsEnabledOffset 0xEFu
#define SEAM_EditWorldScreen_worldNameOffset 0x120u
#define SEAM_EditWorldScreen_displayNameOffset 0x13Eu /* display-name field copied during EditWorld setup */
#define SEAM_ClientInstance_storageOwnerOffset 0x1Cu
#define SEAM_StorageOwner_levelStorageOffset 0x30u
#define SEAM_StorageOwner_commandsOffset 0x58u
#define SEAM_TerrainParticle_init 0x002E323Cu

#define SEAM_SkinRepository_ctor 0x0028EDAC
#define SEAM_SkinRepository_getCurrentSkin 0x0028ED28u
#define SEAM_SkinRepository_loadJsonResource 0x0037D04Cu
/* InitializeModelGeometryTreeAndShaderMetadataBuffers and BuildPendingModelGeometryTreeEntries */
#define SEAM_GeometryGroup_beginBatch 0x0021A204u
#define SEAM_GeometryGroup_buildPending 0x0021A4D8u
#define SEAM_SkinRepository_getSkin 0x006D0458u
#define SEAM_SkinRepository_getSkinPacksByType 0x006D03F8u
#define SEAM_SelectSkinScreen_addSkinPackRow 0x0033F590u
#define SEAM_StartMenu_queryAddOnContentCall 0x002DE8C8u
#define SEAM_StartMenu_mountAddOnContentCall 0x002DE918u
#define SEAM_GetAddOnContentRequiredMemorySize 0x004AB988u
#define SEAM_MountAddOnContent 0x004AB6A4u
#define SEAM_SkinPack_ctor 0x00660334u
#define SEAM_Skin_ctor 0x0058033Cu
#define SEAM_Skin_dtor 0x00580488u
#define SEAM_Skin_setSkinPack 0x00580044u
#define SEAM_SkinRepositoryEntryVector_pushBackMove 0x0090532Cu
#define SEAM_SkinPickerScreen_renderButtonTips 0x0033F0ECu
#define SEAM_SelectSkinScreen_buttonPressed 0x00340924u
#define SEAM_SelectSkinScreen_restoreSelection 0x00340B70u
#define SEAM_Screen_handleButtonDown 0x0061FC74u
#define SEAM_Screen_renderButtonTip 0x00471074u
#define SEAM_LoginPacket_parseSkinMetadata 0x003553A8u
#define SEAM_MinecraftGame_getSkinRepository 0x006C1400u
#define SEAM_MinecraftGame_getSkinGeometryGroup 0x006C14CCu
#define SEAM_ClientNetworkHandler_handleFullChunkDataPacket 0x0048F750u
#define SEAM_LevelChunk_tryChangeState 0x001574F4u
#define SEAM_LevelChunk_setFinalized 0x00156E5Cu
#define SEAM_LevelChunk_deserializeSubChunkLighting 0x0015ADD0u
#define SEAM_LevelChunk_deserializeSubChunk 0x006619A4u
#define SEAM_SubChunk_deserialize 0x006619E0u
#define SEAM_LevelChunk_newSubChunk 0x0015750Cu
#define SEAM_SubChunkBrightnessStorage_allocChecked 0x00484F80u
#define SEAM_ReadOnlyBinaryStream_readItemInstance 0x007E10B0u
#define SEAM_ReadOnlyBinaryStream_getTypeUUID 0x007E2F50u
#define SEAM_ReadOnlyBinaryStream_readTypeShapedRecipe 0x007E1464u
#define SEAM_ReadOnlyBinaryStream_readTypeShapelessRecipe 0x007E1BB4u
#define SEAM_ReadOnlyBinaryStream_IDataInput_vtable 0x009AE7F0u
#define SEAM_ItemInstance_defaultCtor 0x001D28F4u
#define SEAM_BinaryStream_writeItemInstance 0x007D92C8u
#define SEAM_BinaryStream_writeUnsignedVarInt 0x001BC630u
#define SEAM_BinaryStream_writeVarInt 0x001BC620u
#define SEAM_BinaryStream_IDataOutput_vtable 0x009B23ECu
#define SEAM_Recipes_clearRecipes 0x00635DE0u
#define SEAM_FurnaceRecipes_clearRecipes 0x0025EBDCu
#define SEAM_Item_readUserDataDefault 0x0071B13Cu
#define SEAM_ShapedRecipe_ctorFromNetwork 0x001E967Cu
#define SEAM_ShapelessRecipe_ctorFromNetwork 0x002D9700u
#define SEAM_Player_die 0x00605648u
#define SEAM_Mob_die 0x004EB720u
#define SEAM_Mob_dtorDelete 0x004E2FA4u /* Mob-family deleting-destructor thunk */
#define SEAM_RemotePlayer_vtable 0x009A1738u
#define SEAM_ResourcePackRepository_initPacks 0x00450698u
#define SEAM_ResourceLoader_loadBinaryFile 0x00192470u
#define SEAM_ResourceLoader_parseBinaryFile 0x00192578u
#define SEAM_ResourcePack_ctor 0x001E1BA0u
#define SEAM_ResourcePackRepository_registerHelper 0x0045102Cu
#define SEAM_ResourcePackRepository_sortResources 0x00913410u
#define SEAM_ResourcePackRepository_sortBehaviors 0x00913824u
#define SEAM_MinecraftGame_getResourcePackRepository 0x006C16B4u
#define SEAM_ResourcePackManager_rebuildPackGroup 0x003D9704u
#define SEAM_ResourcePackManager_setPackStack 0x003D9D74u
#define SEAM_ResourcePackManager_stacksChanged 0x00701160u      /* would merging the stacks again give another result */
#define SEAM_MinecraftGame_leaveGame_dropPacksCall 0x00231510u /* the second of two, this one reloads */
#define SEAM_ResourcePackStack_constructorFromPacks 0x00379F80u
#define SEAM_ResourcePackStack_getSplitStacks 0x006F1B40u
#define SEAM_ResourcePackStackOwnedPointer_destroy 0x008BA474u
#define SEAM_Level_selectThemeResourcePack 0x00144A90u                /* : Level constructor's theme activation */
#define SEAM_ResourcePack_getManifest 0x006B61BCu                     /* borrowed manifest */
#define SEAM_ResourcePackManifest_getDependentModuleUUIDs 0x00703B28u /* : this, output UUID/version vector */
#define SEAM_ResourcePackRepository_getResourcePackContainingModule 0x00708D90u /* repository, UUID/version pair */
#define SEAM_ExternalFileLevelStorageSource_createLevelStorage 0x004CBFF0u      /* : sret, source, world id, settings */
#define SEAM_ResourcePackMetadataOwnedPointer_destroy 0x008BABFCu
#define SEAM_ResourceLocation_dispatchSlot18 0x0065FA5Cu
#define SEAM_ResourceLocation_dispatchSlot10 0x0065FBA0u
#define SEAM_ConfirmScreen_ctor 0x0020D4B0u
#define SEAM_DeleteWorldConfirmationScreen_ctor 0x005DAF60u
#define SEAM_AchievementWarningScreen_panelSize 0x00A31564u
#define SEAM_Screen_bottomDimensions 0x00919FCCu
#define SEAM_WorldSettingsScreen_updateTexturePack 0x0046337Cu
#define SEAM_WorldSettingsScreen_isPackOwned 0x0040C614u
#define SEAM_ResourcePack_loadResource 0x006B64C0u
#define SEAM_EntityDefinitionGroup_loadResources 0x00410F34u
#define SEAM_EntityDefinitionGroup_constructor 0x004175C8u
#define SEAM_ResourcePackManager_getResourcesOfGroup 0x00701338u
#define SEAM_BehaviorTreeGroup_loadTree 0x003501E0u
#define SEAM_Item_initServerData 0x0056DF94u
#define SEAM_LootTables_cache 0x00B17098u
#define SEAM_LootTables_eraseRange 0x0086CD48u
#define SEAM_DirectoryResourcePack_readResource 0x006FAA74u
#define SEAM_ResourcePack_getFile 0x006B6368u
#define SEAM_ResourcePack_hasResource 0x006B62DCu
#define SEAM_nncxZlib_inflate 0x007C2194u
#define SEAM_nncxZlib_deflate 0x007BF6C0u
#define SEAM_nncxZlib_deflateInit 0x007C0B00u
#define SEAM_nncxZlib_deflateEnd 0x007C07A4u
#define SEAM_nncxZlib_inflateEnd 0x007C3B20u
#define SEAM_nncxZlib_inflateInit2 0x007C3B7Cu
#define SEAM_WorldSettingsScreen_setupTexturePackOption 0x0040C804u
#define SEAM_VectorString_pushBack 0x001214F4u
#define SEAM_StdString_assignRange 0x00104B61u
#define SEAM_Player_tickWorld 0x00607444u
#define SEAM_world_to_chunk_pos 0x0064CA34u
#define SEAM_Mob_getMaxHealth 0x007139FCu
#define SEAM_Mob_getHealth 0x00714334u
#define SEAM_Player_recheckSpawnPosition 0x00603028u
#define SEAM_Entity_distanceToEntitySquared 0x00723B14u
#define SEAM_wasTickedThisTick 0x00695E64u
#define SEAM_LevelChunk_tick 0x0015B678u
#define SEAM_LevelChunk_altTick 0x00158E40u
#define SEAM_LevelChunk_tickBlockEntities_snapshotInitializeHook 0x00158E54u
#define SEAM_LevelChunk_tickBlockEntities_snapshotInitializeResume 0x00158E60u
#define SEAM_LevelChunk_tickBlockEntities_snapshotReleaseHook 0x001592F0u
#define SEAM_LevelChunk_tickBlockEntities_snapshotReleaseResume 0x00159324u
#define SEAM_player_post_tick 0x005F5FE4u
#define SEAM_chunk_offsets_table 0x00B161A8u
#define SEAM_ChunkStorageRecordMap_find 0x008E4C6Cu
#define SEAM_FixedSlotStorageDB_baseDestructor 0x007D8734u
#define SEAM_FixedSlotStorageDB_recordIndex_clear 0x0089F8CCu
#define SEAM_FixedSlotStorageDB_decodeRecord 0x001BEB80u
#define SEAM_FixedSlotStorageDB_loadRecord 0x001BEDC4u
#define SEAM_SaveDiscardedChunks_serializeCall 0x0049BAECu
#define SEAM_SaveDiscardedChunks_saveCall 0x0049BB00u /* 21 or more unloaded chunks per job */
#define SEAM_FixedSlotStorageDB_saveRecord 0x001BEF58u
#define SEAM_FixedSlotStorageDB_saveRecord_guardHook 0x001BEF68u
#define SEAM_FixedSlotStorageDB_saveRecord_guardResume 0x001BEF70u
#define SEAM_FixedSlotStorageDB_saveRecord_unlockedExit 0x001BF17Cu
#define SEAM_LevelChunkStorage_loadChunk_resultHook 0x0041ACA4u
#define SEAM_LevelChunkStorage_loadChunk_resultResume 0x0041ACACu
#define SEAM_LevelChunkStorage_loadChunk_generationHook 0x0041AE34u
#define SEAM_LevelChunkStorage_loadChunk_generationResume 0x0041AE3Cu
#define SEAM_LevelChunkStorage_loadChunk_exit 0x0041AE54u
#define SEAM_FixedSlotStorageDB_validateMagic 0x00689F9Cu
#define SEAM_FixedSlotStorageDB_validateVersion 0x00689FC8u
#define SEAM_StdString_replaceCstrRange 0x00101121u
#define SEAM_FixedSlotStorageDB_allocBuffer 0x00124DE0u
#define SEAM_FileStream_read 0x001AAEC0u
#define SEAM_FileStream_getBuffer 0x001AAF1Cu
#define SEAM_FixedSlotStorageDB_mutexLock 0x00123170u
#define SEAM_FixedSlotStorageDB_mutexUnlock 0x001231B0u
#define SEAM_FixedSlotStorageDB_lookupMeta 0x008B5C78u
#define SEAM_ChunkStorageIndex_assign 0x008B52F4u
#define SEAM_ChunkStorageIndex_load 0x008B556Cu
#define SEAM_ChunkStorageIndex_recordCtor 0x008B52B8u
#define SEAM_ChunkStorageIndex_allocateCall 0x007D7474u
#define SEAM_ChunkStorageIndex_vtable 0x009D7228u
#define SEAM_FixedSlotChunkDatabase_writeRecord 0x001BE6E0u
#define SEAM_FixedSlotChunkDatabase_indexRecord 0x001BE9DCu
#define SEAM_FixedSlotChunkDatabase_vtable 0x0099F79Cu
#define SEAM_FixedSlotDatabase_synchronizeAndFlush 0x007D5104u
#define SEAM_GameHeap_freeIfNonNull 0x002FEA60u
#define SEAM_SdkRecursiveMutex_init 0x0012314Cu
#define SEAM_FileStream_openRead 0x001AB174u
#define SEAM_FileStream_isOpen 0x001AB1BCu
#define SEAM_FileStream_release 0x001AAE54u
#define SEAM_FileStream_close 0x001AB188u
#define SEAM_FileStream_seek 0x001AAEF0u
#define SEAM_FileStream_write 0x001AAE68u
#define SEAM_ChunkRecord_validate 0x003DDD08u
#define SEAM_FixedSlotStorageDB_readRecord 0x001BDCF8u
#define SEAM_FixedSlotStorageDB_writeRecord 0x001BDD84u
#define SEAM_FixedSlotStorageDB_deleteRecord 0x001BE60Cu
#define SEAM_FixedSlotValueDatabase_readSlotCall 0x001F53BCu
#define SEAM_FixedSlotValueDatabase_validateRecord 0x001F53F4u
#define SEAM_FixedSlotValueDatabase_readValue 0x001F53FCu
#define SEAM_FixedSlotValueDatabase_readFailed 0x001F544Cu
#define SEAM_ChunkStorage_vtable 0x009BB52Cu
#define SEAM_StorageSource_getChunkList 0x001BED48u
#define SEAM_StorageSource_getChunk 0x001BEDBCu
#define SEAM_StorageSource_saveChunk 0x001BEE64u
#define SEAM_StorageSource_freeChunk 0x001BEF40u
#define SEAM_StorageSource_deleteChunk 0x001BF02Cu
#define SEAM_StorageSource_flush 0x001BF078u
#define SEAM_ChunkStorage_freeRecord 0x001BD738u
#define SEAM_ChunkStorage_allocRecord 0x001BD774u
#define SEAM_Mob_getArmorSlot 0x00714254u
#define SEAM_ContainerInventoryScreen_setItemSlot 0x0042DF94u
#define SEAM_ContainerInventoryScreen_getItemSlot 0x0042E0E4u
#define SEAM_ContainerInventoryScreen_swapItemSlots 0x0042E1F4u
#define SEAM_ContainerInventoryScreen_setupNavigation 0x0042F02Cu
#define SEAM_ContainerInventoryScreen_getItem 0x00706948u
#define SEAM_ContainerInventoryScreen_isValidSlot 0x00706AA4u
#define SEAM_ContainerInventoryScreen_getMaxStackSizeForSlot 0x00706A14u
#define SEAM_BaseSurvivalScreen_container_findOrInsert 0x008E270Cu
#define SEAM_LocalPlayer_setOffhandSlot 0x00194CE0u
#define SEAM_ClearSelection 0x0062D3E0u
#define SEAM_ItemInstance_copyCtor 0x001D2768u
/* inventory change sync, every tick from LocalPlayer::normalTick (0x0019394C) on the sync at player+0x19A0:
   copies slots into a new vector (getItems, vtable +24), compares w/ cached one at +0x0C, reports changes via
   owner (+0x08) vtable +0x574 */
#define SEAM_ContainerSync_broadcastChanges 0x0034DB70u
#define SEAM_PlayerInventorySync_vtable 0x009A560Cu /* getItems = 0x00221280: container (+0x1C) slots 9.. */
#define SEAM_ItemInstance_matches 0x006B2B4Cu        /* item, aux, tag, block lists and count; no allocation */
#define SEAM_canStack 0x006FC434u
#define SEAM_ItemInstance_copy 0x001D2200u
#define SEAM_ItemInstance_clear 0x001D20E0u
#define SEAM_GetMapUuid 0x0062F3F4u
#define SEAM_Level_doesMapExist 0x005C5DF0u
#define SEAM_MapItem_getBlockEntity 0x00637F54u
#define SEAM_Level_getMapSavedData 0x005C869Cu
#define SEAM_Level_createMapSavedData 0x005C9638u
#define SEAM_Level_createMapSavedDataInternal 0x005C9838u
#define SEAM_MapItem_setMapId 0x0062F1BCu
#define SEAM_MapItem_setMapSavedData 0x0062F23Cu
#define SEAM_MapItemSavedData_init 0x0032790Cu
#define SEAM_MapItemSavedData_constructor 0x003279C0u
#define SEAM_MapItemSavedData_destructor 0x00327B3Cu
#define SEAM_MapItemDataPacket_applyToMap 0x0071014Cu
#define SEAM_ClientNetworkHandler_handleMapItemDataPacket 0x003ECE38u
#define SEAM_Player_add 0x003F94A0u
#define SEAM_Recipes_definitionItem 0x007CA74Cu
#define SEAM_Recipes_definitionPair 0x007CA97Cu
#define SEAM_Recipes_addShaped3Rows 0x006367C0u
#define SEAM_Recipes_defVecClear 0x008FF4F0u
#define SEAM_CreativeItemList_push 0x0056E108u
#define SEAM_Texture_getImageBuffer 0x001B340Cu
#define SEAM_Colormap_decodeRgbaHook 0x001C7764u
#define SEAM_Colormap_decodeRgbaResume 0x001C7770u
#define SEAM_MinecraftGame_loadColorLookupPalettes 0x0022A8E8u
#define SEAM_LevelChunk_ensureBiomeColors 0x001585C8u
#define SEAM_Core_imageBuffer 0x004F0C44u
#define SEAM_Texture_flush 0x001B34B4u
#define SEAM_CompoundTag_putBoolean 0x0018184Cu
#define SEAM_CompoundTag_getBoolean 0x006A0A4Cu
#define SEAM_Tag_map_display_players 0x00A34330u
#define SEAM_LeavesBlock_mLeaves 0x00A34774u
#define SEAM_LeavesBlock_mLeaves2 \
    0x00A349CCu /* paired with mLeaves in CFireBlock__construct. 0x00A348A8 is mInvisibleBedrock */
#define SEAM_LeavesBlock_setGraphicsMode 0x0067B7D4u
#define SEAM_LevelRenderer_onOptionsChanged 0x00222684u
#define SEAM_LevelRendererCamera_onViewRadiusChanged 0x003C7164u
#define SEAM_LevelRendererCamera_queueChunk 0x003C4530u
#define SEAM_LevelRendererCamera_farAlphaQueueHook 0x003C45C4u
#define SEAM_LevelRendererCamera_farAlphaQueueResume 0x003C45CCu
#define SEAM_LevelRendererCamera_farSeasonalQueueHook 0x003C459Cu
#define SEAM_LevelRendererCamera_farSeasonalQueueResume 0x003C45A4u
#define SEAM_RenderChunk_drawLayer 0x001A6ED0u /* (chunk, render pass, double time in d0) */
#define SEAM_RenderChunk_emitFaces 0x001A72CCu
#define SEAM_RenderChunk_endRebuild 0x001A5BF4u
#define SEAM_RenderChunk_resetForRebuild 0x001A68C0u
#define SEAM_RenderChunk_releaseCachedMesh 0x001A768Cu
#define SEAM_RenderChunk_markDirty 0x001A7460u
#define SEAM_RenderChunk_farBiomeAlphaHook 0x001A6FDCu
#define SEAM_RenderChunk_farBiomeAlphaResume 0x001A6FE4u
#define SEAM_RenderChunk_farBiomeAlphaEnd 0x001A6FF8u
#define SEAM_std_shared_ptr_assign 0x008B1150u
#define SEAM_ClientInstance_getScreenChooser 0x006C13E8u
#define SEAM_CreativeItemList_initialize 0x0056E450u
#define SEAM_ReadOnlyBinaryStream_readVarInt64 0x007E1B3Cu
#define SEAM_ReadOnlyBinaryStream_readEntityUniqueID 0x007E1B54u
#define SEAM_SubChunk_new 0x00661D80u
#define SEAM_SubChunk_ctor 0x00661CDCu
#define SEAM_SubChunk_dtor 0x00661D70u
#define SEAM_Brightness_free 0x00484F70u
#define SEAM_BaseCommandBlock_onUpdated 0x004099B8u
#define SEAM_CommandBlockEntity_updateBlock 0x00172DC4u
#define SEAM_BlockPos_ctor_Vec3 0x00582C7Cu
#define SEAM_BlockPos_fromVec3 0x0064A984u
#define SEAM_Level_addTerrainParticle 0x005C7BA4u
#define SEAM_SkinInfo_resolveSkin 0x001EBE8Cu
#define SEAM_Tessellator_color 0x001B1F00u
#define SEAM_Tessellator_setFormat 0x001B2300u
#define SEAM_Tessellator_format_PosUVColor 0x00B0E320u
#define SEAM_Tessellator_canRender 0x006AC024u
#define SEAM_Tessellator_drawMaterial 0x001B1E68u
#define SEAM_cfguInit 0x00123590u
#define SEAM_cfguExit 0x0012366Cu
#define SEAM_cfguGetConfigInfoBlk2 0x001238B0u /* out, size, block ID: cfg:u GetConfigInfoBlk2 result */
#define SEAM_nn_fnd_DateTime_GetNow 0x00123CECu
#define SEAM_Random_genInt 0x0057F3F8u
#define SEAM_Random_nextIntBound_remainderCall 0x0061E6D8u
#define SEAM_Sdk_unsignedDivideModulo 0x002FFF64u
/* TreeFeature leaf corner: replace raw / 2 divmod result with MCPE's raw & 1 */
#define SEAM_TreeFeature_leafCornerRemainderCall 0x006ACF84u
#define SEAM_OreFeature_angleHook 0x00697A5Cu
#define SEAM_OreFeature_angleContinue 0x00697A64u
#define SEAM_OreFeature_minimumBlockPosCall 0x00697CA0u
#define SEAM_OreFeature_maximumBlockPosCall 0x00697CC0u
#define SEAM_LightingQueue_push 0x008EA97Cu
#define SEAM_LightingQueue_pop 0x008EA8CCu
#define SEAM_LightingQueue_destroy 0x008EAB8Cu
#define SEAM_Entity_intersects 0x005E87F8u
#define SEAM_Entity_subHit 0x005E9E94u
#define SEAM_Entity_turn 0x005F62CCu
#define SEAM_PathNavigation_canUpdatePath 0x00281DA0u
#define SEAM_PathNavigation_createPath 0x00281E84u
#define SEAM_NearestAttackableTargetGoal_canUse 0x004980D4u
#define SEAM_LookControl_tick 0x0019A4F8u
#define SEAM_Recipes_registerRecipes 0x00638CC0u
#define SEAM_EmptyMapItem_use 0x006AF990u
#define SEAM_Item_mCreativeList 0x00B0D744u
#define SEAM_external_join_readiness 0x002692C0u
#define SEAM_LevelRendererCamera_renderClouds 0x003C5080u
#define SEAM_ShaderParameters_global 0x00A39A0Cu
#define SEAM_ShaderConstants_updateMatrices 0x004F7B40u
#define SEAM_ShaderConstants_flushAttached 0x00503E48u
#define SEAM_GlobalMatrixShaderConstants_matrixStacks 0x00A358B0u
#define SEAM_ShaderStage_setConstantFloat 0x004B12BCu
#define SEAM_ShaderStage_state 0x00B323F8u
#define SEAM_ShaderStage_floatDirtyGroupHook 0x004B7928u
#define SEAM_ShaderStage_floatDirtyGroupResume 0x004B7930u
#define SEAM_ShaderStage_floatDirtyGroupNext 0x004B7A2Cu
#define SEAM_ShaderBinary_create 0x004AEACCu
#define SEAM_ShaderBinary_release 0x004B03A0u
#define SEAM_ShaderProgram_prepare 0x004AE710u
#define SEAM_VertexShaderResource_createBinaryCall 0x004FBB9Cu
#define SEAM_VertexShaderResource_prepareProgramCall 0x004FBBACu
#define SEAM_VertexShaderResource_setLoaded 0x004FBBDCu

/* music scheduler, native fading and per-channel volume */
#define SEAM_MusicManager_tick 0x001DADD4u
#define SEAM_MinecraftGame_getSituationalMusic 0x00229BE0u /* reads the local player's BlockSource dimension */
#define SEAM_MinecraftGame_musicManagerOffset 0xE0u
#define SEAM_MusicManager_menuContext 0x00AC6268u /* 00229BE0 default context */
#define SEAM_SoundEngine_playMusic 0x001AE1F8u
#define SEAM_SoundEngine_fadeToStopMusic 0x001AD380u
#define SEAM_SoundSystemFMOD_update 0x002DDA68u
#define SEAM_FMOD_Channel_Stop 0x00545420u
#define SEAM_FMOD_Channel_SetVolume 0x0054549Cu
#define SEAM_SoundEngine_catalogLoadCall 0x001ACF00u
#define SEAM_MinecraftGame_startSoundPreloadOnce 0x0022744Cu
#define SEAM_SoundDefinitions_selectRecord 0x006D9D60u
#define SEAM_Map_getOrInsert 0x008E3728u
#define SEAM_SoundDefinitions_map_getOrInsert SEAM_Map_getOrInsert
#define SEAM_SoundSystemFMOD_load 0x002DCF40u
#define SEAM_SoundSystemFMOD_createStreamCall 0x002DD0E4u
#define SEAM_FMOD_System_CreateSound 0x00544CA0u
#define SEAM_FMOD_System_CreateStream 0x00544CF0u
#define SEAM_SoundNameMap_find 0x008DF57Cu
#define SEAM_SoundNameMap_erase 0x00862CC4u
#define SEAM_AtomicState_tryChangeState 0x00108FA0u
#define SEAM_AtomicStore 0x00108F8Cu
#define SEAM_FMOD_Channel_IsPlaying 0x0054543Cu
#define SEAM_FMOD_Sound_GetSubSound 0x0053E010u
#define SEAM_FMOD_Sound_Release 0x0053E11Cu
#define SEAM_Options_setByte 0x00632644u

#define SEAM_LevelBuilder_setDirty 0x001D8348u /* native Bounds/subchunk rebuild path */
#define SEAM_LevelBuilder_constructor 0x001D8760u
#define SEAM_ChunkLayerQueue_allocationHook 0x003A695Cu
#define SEAM_ChunkLayerQueue_allocationResume 0x003A6984u
#define SEAM_ChunkLayerQueue_extraStrideHook 0x003A585Cu
#define SEAM_ChunkLayerQueue_extraStrideResume 0x003A5864u
#define SEAM_ChunkLayerQueue_additionalStrideHook 0x003A5898u
#define SEAM_ChunkLayerQueue_additionalStrideResume 0x003A58A0u
#define SEAM_ChunkLayerQueue_primaryStrideHook 0x003A58BCu
#define SEAM_ChunkLayerQueue_primaryStrideResume 0x003A58C4u
#define SEAM_ChunkLayerQueue_layerStrideHook 0x003A5CE8u
#define SEAM_ChunkLayerQueue_layerStrideResume 0x003A5CF0u
#define SEAM_ChunkLayerQueue_resetStrideHook 0x003A666Cu
#define SEAM_ChunkLayerQueue_resetStrideResume 0x003A6674u
#define SEAM_ChunkLayerQueue_append 0x0014FC0Cu
#define SEAM_ChunkLayerQueue_isEmpty 0x0014FC60u
#define SEAM_ChunkLayerQueue_clear 0x0014FC78u
#define SEAM_ChunkLayerQueue_endCursor 0x0014FC3Cu
#define SEAM_ChunkLayerQueue_current 0x0014FC8Cu
#define SEAM_ChunkLayerQueue_advanceCursor 0x0014FCA0u
#define SEAM_ChunkLayerQueue_setVertices 0x0014FC00u
#define SEAM_LevelBuilder_deferredBuilderCountHook 0x001D87A0u
#define SEAM_LevelBuilder_deferredBuilderCountResume 0x001D87A8u
#define SEAM_LevelBuilder_destructor 0x001D88B4u
#define SEAM_LevelBuilder_tryRebuild 0x001D5738u
#define SEAM_LevelBuilder_completeRebuild 0x004931A0u
#define SEAM_LevelBuilder_completionVtable 0x009C508Cu /* clone, -, delete, completeRebuild */
#define SEAM_LevelBuilder_queueRebuild 0x001D62E0u
#define SEAM_LevelBuilder_rebuildTask 0x004993E4u
#define SEAM_RenderChunk_updateDistance 0x001A6BD8u
#define SEAM_LevelBuilder_urgentPriorityHook 0x001D643Cu
#define SEAM_LevelBuilder_urgentPriorityResume 0x001D6454u
#define SEAM_LevelBuilder_distancePriorityResume 0x001D6444u
#define SEAM_LevelBuilder_dirtyRangeMinimumHook 0x001D85DCu
#define SEAM_LevelBuilder_dirtyRangeMinimumResume 0x001D85E4u
#define SEAM_LevelBuilder_dirtyRangeMaximumHook 0x001D8618u
#define SEAM_LevelBuilder_dirtyRangeMaximumResume 0x001D8620u
#define SEAM_LevelBuilder_completedMeshHeightHook 0x001D8280u
#define SEAM_LevelBuilder_completedMeshHeightResume 0x001D8288u
#define SEAM_BlockSource_getLoadedHeight_countHook 0x00178938u
#define SEAM_BlockSource_getLoadedHeight_countResume 0x00178940u
#define SEAM_BlockTessellatorCache_getBlock_heightHook 0x00408FA4u
#define SEAM_BlockTessellatorCache_getBlock_heightResume 0x00408FACu
#define SEAM_BlockTessellatorCache_getLightColor_heightHook 0x00408C00u
#define SEAM_BlockTessellatorCache_getLightColor_heightResume 0x00408C08u
#define SEAM_BlockTessellatorCache_getLightColor_belowHeightHook 0x00408D00u
#define SEAM_BlockTessellatorCache_getLightColor_belowHeightResume 0x00408D08u
#define SEAM_RenderChunkBuilder_seesSkyDirectly_sectionHook 0x003A5B40u
#define SEAM_RenderChunkBuilder_seesSkyDirectly_sectionResume 0x003A5B5Cu
#define SEAM_LevelRendererCamera_chunkCacheHeightHook 0x003C6CD8u
#define SEAM_LevelRendererCamera_chunkCacheHeightResume 0x003C6CE4u
#define SEAM_LevelRendererCamera_chunkSlotHeightHook 0x003C6D90u
#define SEAM_LevelRendererCamera_chunkSlotHeightResume 0x003C6D9Cu
#define SEAM_LevelRendererCamera_columnHeightHook 0x003C7DA8u
#define SEAM_LevelRendererCamera_columnHeightResume 0x003C7DB0u

#define SEAM_ClientInput_menuButtonDown 0x003E86E4u /* 00422A28 registered callbacks */
#define SEAM_ClientInput_menuButtonUp 0x003E8970u
#define SEAM_Screen_dispatchTouch 0x006205E8u /* native HID press/release dispatch */

#define SEAM_Bounds_ctor_minHeightHook 0x005E5E34u
#define SEAM_EndGenerator_islandHeight 0x0046DABCu
#define SEAM_EndSpikes_getForLevel 0x004068F8u
#define SEAM_EndSpike_ctor 0x001EF31Cu
#define SEAM_Level_getSeed 0x0073F3A8u
#define SEAM_TheEndDimension_spawnHeight 0x006DA6CCu
#define SEAM_EndFight_gatewaySpawnLoadHook 0x0025A954u
#define SEAM_EndFight_gatewaySpawnLoadResume 0x0025A95Cu
#define SEAM_EndFight_gatewaySpawnStoreHook 0x0025A994u
#define SEAM_EndFight_gatewaySpawnStoreResume 0x0025A99Cu
#define SEAM_EndDragon_pathHeightLimitLoad 0x00185170u
#define SEAM_EndDragon_pathHeightLimitCompare 0x0018517Cu
#define SEAM_EndFight_initialDragonHeight 0x0025C734u
#define SEAM_EndCityFeature_isFeatureChunk 0x002591B0u
#define SEAM_EndCityStart_groundHeight 0x001C56D0u
#define SEAM_NetherBridgeFeature_isFeatureChunk 0x003D18A8u
#define SEAM_LevelChunk_destructor 0x0015CF14u
#define SEAM_LevelChunk_getAboveTopSolidBlock 0x00159D28u
#define SEAM_EndPopulation_radiusHook 0x0046C968u
#define SEAM_EndPopulation_radiusResume 0x0046C978u
#define SEAM_EndPopulation_skipOuter 0x0046CF6Cu
#define SEAM_EndPopulation_islandHeightHook 0x0046C9D0u
#define SEAM_EndPopulation_islandHeightResume 0x0046C9D8u
#define SEAM_EndPopulation_gatewayBoxHook 0x0046CFBCu
#define SEAM_EndPopulation_gatewayBoxResume 0x0046CFC4u
#define SEAM_EndPopulation_gatewayIslandHook 0x0046D048u
#define SEAM_EndPopulation_gatewayIslandResume 0x0046D050u
#define SEAM_EndCityStart_minHeightHook 0x001C5A50u
#define SEAM_EndCityStart_minHeightResume 0x001C5A58u
#define SEAM_EndGateway_landingMaxHook 0x0040F9ACu
#define SEAM_EndGateway_findExitPortal 0x0040EF18u
#define SEAM_TheEndDimension_addGatewayChunkSource 0x002E39C0u
#define SEAM_EndGateway_landingMaxResume 0x0040F9B4u
#define SEAM_EndGateway_tallestHeightHook 0x0040F6CCu
#define SEAM_EndGateway_tallestHeightResume 0x0040F6D4u
#define SEAM_EndGenerator_getHeights 0x0046C138u
#define SEAM_EndGenerator_prepareHeights 0x0046D590u
#define SEAM_EndGenerator_vtable 0x009C3D34u
#define SEAM_EndGenerator_threadAllocateSize 0x008CB0D4u
#define SEAM_EndGenerator_threadClearSize 0x008CB0E4u
#define SEAM_EndGenerator_threadConstructSize 0x008CB0F4u
#define SEAM_EndGenerator_loadClearSize 0x0046E3F0u
#define SEAM_EndGenerator_loadCapacity 0x0046E3F8u
#define SEAM_EndGenerator_loadHeight 0x0046E410u
#define SEAM_EndGenerator_loadEnd 0x0046E420u
#define SEAM_LevelChunk_addedBlocks_startHeightHook 0x0015C068u
#define SEAM_LevelChunk_addedBlocks_startHeightResume 0x0015C070u
#define SEAM_LevelChunk_addedBlocks_nextCellHook 0x0015C0C8u
#define SEAM_LevelChunk_addedBlocks_nextCellResume 0x0015C0D0u
#define SEAM_LevelChunk_addedBlocks_endHeightHook 0x0015C0D8u
#define SEAM_LevelChunk_addedBlocks_endHeightResume 0x0015C0E0u
#define SEAM_BlockSource_findGround_sectionCountHook 0x00179BD4u
#define SEAM_BlockSource_findGround_sectionCountResume 0x00179BDCu
#define SEAM_StructureTemplate_placeBlocks_heightCompare 0x00380A28u
#define SEAM_StructureTemplate_placeBlocks_heightBranch 0x00380A2Cu
#define SEAM_StructureTemplate_placeEntities_heightCompare 0x003810BCu
#define SEAM_StructureTemplate_placeEntities_heightBranch 0x003810C0u
#define SEAM_Bounds_ctor_minHeightResume 0x005E5E3Cu
#define SEAM_Bounds_ctor_maxHeightHook 0x005E5E68u
#define SEAM_Bounds_ctor_maxHeightResume 0x005E5E80u
#define SEAM_Bounds_ctor_maxHeightClampedResume 0x005E5E88u
#define SEAM_LevelChunk_setUnsaved 0x00156580u
#define SEAM_LevelChunk_changeState 0x00156C44u /* direct dimension-generation call site */
#define SEAM_LevelChunk_tick_randomRangeHook 0x00156B18u
#define SEAM_LevelChunk_tick_randomRangeResume 0x00156B20u
#define SEAM_LevelChunk_tick_randomHeightHook 0x00156B44u
#define SEAM_LevelChunk_tick_randomHeightResume 0x00156B54u
#define SEAM_LevelChunk_recalcHeight_sectionCountHook 0x00156F6Cu
#define SEAM_LevelChunk_recalcHeight_sectionCountResume 0x00156F74u
#define SEAM_LevelChunk_setGenerator 0x0015718Cu /* direct dimension-generation call site */
#define SEAM_LevelChunk_getBrightness 0x00157240u
#define SEAM_LevelChunk_createSubchunk 0x00157340u
#define SEAM_LevelChunk_setAllBlockIDs 0x00157390u
#define SEAM_LevelChunk_setAllBlockData 0x00157A88u
#define SEAM_LevelChunk_setBlockMutation_sectionHook 0x00157C9Cu
#define SEAM_LevelChunk_setBlockMutation_sectionResume 0x00157CB8u
#define SEAM_LevelChunk_getRawBrightness 0x001584FCu
#define SEAM_LevelChunk_getTopRainBlockPos_sectionCountHook 0x001596FCu
#define SEAM_LevelChunk_getTopRainBlockPos_sectionCountResume 0x00159704u
#define SEAM_LevelChunk_recomputeHeightMap 0x001597E4u
#define SEAM_LevelChunk_getTopSolidBlock_sectionCountHook 0x00159D44u
#define SEAM_LevelChunk_getTopSolidBlock_sectionCountResume 0x00159D4Cu
#define SEAM_LevelChunk_relight_initialCountHook 0x0015AA78u
#define SEAM_LevelChunk_relight_initialCountResume 0x0015AA80u
#define SEAM_LevelChunk_deserializeSubChunkLighting_countHook 0x0015ADD8u
#define SEAM_LevelChunk_deserializeSubChunkLighting_countResume 0x0015ADE0u
#define SEAM_LevelChunk_deserializeSubChunkLighting_rangeHook 0x0015AE18u
#define SEAM_LevelChunk_deserializeSubChunkLighting_rangeResume 0x0015AE20u
#define SEAM_LevelChunk_deserializeStorage_rangeHook 0x0015AFE4u
#define SEAM_LevelChunk_deserializeStorage_rangeResume 0x0015AFECu
#define SEAM_LevelChunk_tick_dirtyMaxHook 0x0015B950u
#define SEAM_LevelChunk_tick_dirtyMaxResume 0x0015B9A4u
#define SEAM_LevelChunk_tick_dirtyIncrementHook 0x0015BF04u
#define SEAM_LevelChunk_tick_dirtyIncrementResume 0x0015BF44u
#define SEAM_LevelChunk_setSaved 0x0015C24Cu
#define SEAM_LevelChunk_saveAcknowledgementCall 0x004CC17Cu
#define SEAM_FixedSlotChunkStorage_discardedEraseCall 0x004CC454u
#define SEAM_FixedSlotChunkStorage_eraseDiscardedRange 0x00816298u
#define SEAM_FixedSlotChunkStorage_acquireDiscarded 0x0041A0D4u
#define SEAM_LevelChunk_setBlockMutation_returnHook 0x00157DE8u
#define SEAM_LevelChunk_setLight 0x0015C2B4u
#define SEAM_LevelChunk_constructor 0x0015C7A8u
#define SEAM_LevelChunk_destructor_sectionsHook 0x0015D0CCu
#define SEAM_LevelChunk_destructor_sectionsResume 0x0015D0D4u
#define SEAM_BlockSource_getLightColor 0x00175F28u
#define SEAM_BlockSource_setBlockMutation_sectionHook 0x00176CF8u
#define SEAM_MegaTree_clearanceSectionHook 0x006D5F00u
#define SEAM_RuntimeSection_CItemEntity__tick_155358_hook 0x155358u
#define SEAM_RuntimeSection_CItemEntity__tick_155358_resume 0x155374u
#define SEAM_RuntimeSection_FUN_00167610_1676d4_hook 0x1676d4u
#define SEAM_RuntimeSection_FUN_00167610_1676d4_resume 0x1676f0u
#define SEAM_RuntimeSection_CBlockEntity__tick_173810_hook 0x173810u
#define SEAM_RuntimeSection_CBlockEntity__tick_173810_resume 0x17382cu
#define SEAM_RuntimeSection_CBlockSource__getBlockIdAtCoordinates_17486c_hook 0x17486cu
#define SEAM_RuntimeSection_CBlockSource__getBlockIdAtCoordinates_17486c_resume 0x174884u
#define SEAM_RuntimeSection_CLocalPlayer__tickPassengers_195e48_hook 0x195e48u
#define SEAM_RuntimeSection_CLocalPlayer__tickPassengers_195e48_resume 0x195e64u
#define SEAM_RuntimeSection_NotifyRailObserversForMatchingChunkBlocks_20799c_hook 0x20799cu
#define SEAM_RuntimeSection_NotifyRailObserversForMatchingChunkBlocks_20799c_resume 0x2079b8u
#define SEAM_RuntimeSection_CExperienceOrb__tick_213f34_hook 0x213f34u
#define SEAM_RuntimeSection_CExperienceOrb__tick_213f34_resume 0x213f50u
#define SEAM_RuntimeSection_CFindBlockBehaviorTreeNode__tick_2159f0_hook 0x2159f0u
#define SEAM_RuntimeSection_CFindBlockBehaviorTreeNode__tick_2159f0_resume 0x215a10u
#define SEAM_RuntimeSection_CPlaceBlockBehaviorTreeNode__tick_2832c0_hook 0x2832c0u
#define SEAM_RuntimeSection_CPlaceBlockBehaviorTreeNode__tick_2832c0_resume 0x2832dcu
#define SEAM_RuntimeSection_PlayNoteBlockIfSpaceAbove_3337b0_hook 0x3337b0u
#define SEAM_RuntimeSection_PlayNoteBlockIfSpaceAbove_3337b0_resume 0x3337c8u
#define SEAM_RuntimeSection_CreateBlockOcclusionNodeAtPosition_3539b0_hook 0x3539b0u
#define SEAM_RuntimeSection_CreateBlockOcclusionNodeAtPosition_3539b0_resume 0x3539ccu
#define SEAM_RuntimeSection_TryTeleportEntityToValidPosition_386c18_hook 0x386c18u
#define SEAM_RuntimeSection_TryTeleportEntityToValidPosition_386c18_resume 0x386c30u
#define SEAM_RuntimeSection_CBlockPatternBuilder__findMatchNearPosition_3b44b8_hook 0x3b44b8u
#define SEAM_RuntimeSection_CBlockPatternBuilder__findMatchNearPosition_3b44b8_resume 0x3b44d4u
#define SEAM_RuntimeSection_CLevelRendererPlayer__computeCameraRotationForBedOrVehicle_3cea6c_hook 0x3cea6cu
#define SEAM_RuntimeSection_CLevelRendererPlayer__computeCameraRotationForBedOrVehicle_3cea6c_resume 0x3cea88u
#define SEAM_RuntimeSection_COcelotSitOnBlockGoal__isValidTargetBlock_3f8a30_hook 0x3f8a30u
#define SEAM_RuntimeSection_COcelotSitOnBlockGoal__isValidTargetBlock_3f8a30_resume 0x3f8a4cu
#define SEAM_RuntimeSection_TryExtinguishFireAtPosition_40e7ec_hook 0x40e7ecu
#define SEAM_RuntimeSection_TryExtinguishFireAtPosition_40e7ec_resume 0x40e808u
#define SEAM_RuntimeSection_CHellRandomLevelSource__getMobSpawnListAtPosition_41d14c_hook 0x41d14cu
#define SEAM_RuntimeSection_CHellRandomLevelSource__getMobSpawnListAtPosition_41d14c_resume 0x41d168u
#define SEAM_RuntimeSection_CheckMinecartRailBelow_431db4_hook 0x431db4u
#define SEAM_RuntimeSection_CheckMinecartRailBelow_431db4_resume 0x431dccu
#define SEAM_RuntimeSection_CControlledByPlayerGoal__tick_442890_hook 0x442890u
#define SEAM_RuntimeSection_CControlledByPlayerGoal__tick_442890_resume 0x4428acu
#define SEAM_RuntimeSection_Horse_playStepSound_5c09f4_hook 0x5c09f4u
#define SEAM_RuntimeSection_Horse_playStepSound_5c09f4_resume 0x5c0a10u
#define SEAM_RuntimeSection_CLevel__applyMaterialCurrentToEntity_5cb860_hook 0x5cb860u
#define SEAM_RuntimeSection_CLevel__applyMaterialCurrentToEntity_5cb860_resume 0x5cb87cu
#define SEAM_RuntimeSection_Mob_getWalkTargetValue_5e5bb0_hook 0x5e5bb0u
#define SEAM_RuntimeSection_Mob_getWalkTargetValue_5e5bb0_resume 0x5e5bc8u
#define SEAM_RuntimeSection_CPlayer__stopSleepAndUpdateSpawnPosition_600940_hook 0x600940u
#define SEAM_RuntimeSection_CPlayer__stopSleepAndUpdateSpawnPosition_600940_resume 0x60095cu
#define SEAM_RuntimeSection_GetBrightnessWithMagmaBelowCheck_62f6fc_hook 0x62f6fcu
#define SEAM_RuntimeSection_GetBrightnessWithMagmaBelowCheck_62f6fc_resume 0x62f718u
#define SEAM_RuntimeSection_CVillage__canSpawnAt_646c08_hook 0x646c08u
#define SEAM_RuntimeSection_CVillage__canSpawnAt_646c08_resume 0x646c28u
#define SEAM_RuntimeSection_BroadcastBlockAndBlockEntityUpdate_66c558_hook 0x66c558u
#define SEAM_RuntimeSection_BroadcastBlockAndBlockEntityUpdate_66c558_resume 0x66c574u
#define SEAM_RuntimeSection_CExplosion__finalizeExplosion_66fb80_hook 0x66fb80u
#define SEAM_RuntimeSection_CExplosion__finalizeExplosion_66fb80_resume 0x66fb98u
#define SEAM_RuntimeSection_CExplosion__finalizeExplosion_6700e0_hook 0x6700e0u
#define SEAM_RuntimeSection_CExplosion__finalizeExplosion_6700e0_resume 0x6700f8u
#define SEAM_RuntimeSection_CExplosion__finalizeExplosion_670284_hook 0x670284u
#define SEAM_RuntimeSection_CExplosion__finalizeExplosion_670284_resume 0x6702a0u
#define SEAM_RuntimeSection_CGlassBottleItem__useAtBlockHit_690674_hook 0x690674u
#define SEAM_RuntimeSection_CGlassBottleItem__useAtBlockHit_690674_resume 0x690690u
#define SEAM_RuntimeSection_CBucketItem__placeContainedLiquid_690d8c_hook 0x690d8cu
#define SEAM_RuntimeSection_CBucketItem__placeContainedLiquid_690d8c_resume 0x690da8u
#define SEAM_RuntimeSection_CGrassBlock__applyBonemeal_694a08_hook 0x694a08u
#define SEAM_RuntimeSection_CGrassBlock__applyBonemeal_694a08_resume 0x694a20u
#define SEAM_RuntimeSection_CCactusBlock__tick_69f680_hook 0x69f680u
#define SEAM_RuntimeSection_CCactusBlock__tick_69f680_resume 0x69f69cu
#define SEAM_RuntimeSection_CCactusBlock__tick_69f814_hook 0x69f814u
#define SEAM_RuntimeSection_CCactusBlock__tick_69f814_resume 0x69f830u
#define SEAM_RuntimeSection_CFlowerBlock__applyBonemeal_6a283c_hook 0x6a283cu
#define SEAM_RuntimeSection_CFlowerBlock__applyBonemeal_6a283c_resume 0x6a2854u
#define SEAM_RuntimeSection_CPistonBlock__neighborChanged_6a91c0_hook 0x6a91c0u
#define SEAM_RuntimeSection_CPistonBlock__neighborChanged_6a91c0_resume 0x6a91dcu
#define SEAM_RuntimeSection_ScheduleSequentialChainCommandBlocks_6aec78_hook 0x6aec78u
#define SEAM_RuntimeSection_ScheduleSequentialChainCommandBlocks_6aec78_resume 0x6aec94u
#define SEAM_RuntimeSection_CMinecartItem__useAtBlockHit_6b3a0c_hook 0x6b3a0cu
#define SEAM_RuntimeSection_CMinecartItem__useAtBlockHit_6b3a0c_resume 0x6b3a28u
#define SEAM_RuntimeSection_CMushroomBlock__tick_6c1c98_hook 0x6c1c98u
#define SEAM_RuntimeSection_CMushroomBlock__tick_6c1c98_resume 0x6c1cb4u
#define SEAM_RuntimeSection_CSoulSandBlock__isPathfindable_6c4310_hook 0x6c4310u
#define SEAM_RuntimeSection_CSoulSandBlock__isPathfindable_6c4310_resume 0x6c432cu
#define SEAM_RuntimeSection_CheckNavigationBlockVolume_6ce364_hook 0x6ce364u
#define SEAM_RuntimeSection_CheckNavigationBlockVolume_6ce364_resume 0x6ce380u
#define SEAM_RuntimeSection_MeltFrostedIceAndPropagateToNeighbors_6d431c_hook 0x6d431cu
#define SEAM_RuntimeSection_MeltFrostedIceAndPropagateToNeighbors_6d431c_resume 0x6d4338u
#define SEAM_RuntimeSection_CFrostedIceBlock__countFrostedIceNeighbors_6d4684_hook 0x6d4684u
#define SEAM_RuntimeSection_CFrostedIceBlock__countFrostedIceNeighbors_6d4684_resume 0x6d46a0u
#define SEAM_RuntimeSection_CCarpetBlock__canSurviveAt_6da870_hook 0x6da870u
#define SEAM_RuntimeSection_CCarpetBlock__canSurviveAt_6da870_resume 0x6da88cu
#define SEAM_RuntimeSection_CLeavesBlock__shouldRenderFace_6e5c58_hook 0x6e5c58u
#define SEAM_RuntimeSection_CLeavesBlock__shouldRenderFace_6e5c58_resume 0x6e5c74u
#define SEAM_RuntimeSection_CSpawnEggItem__useAtBlockHit_6ee40c_hook 0x6ee40cu
#define SEAM_RuntimeSection_CSpawnEggItem__useAtBlockHit_6ee40c_resume 0x6ee428u
#define SEAM_RuntimeSection_CSaplingBlock__matchesVariantAt_72f0fc_hook 0x72f0fcu
#define SEAM_RuntimeSection_CSaplingBlock__matchesVariantAt_72f0fc_resume 0x72f118u
#define SEAM_RuntimeSection_SampleLeafColorNoiseBasedOnHeightmapCover_73dce4_hook 0x73dce4u
#define SEAM_RuntimeSection_SampleLeafColorNoiseBasedOnHeightmapCover_73dce4_resume 0x73dd00u
#define SEAM_RuntimeSection_UpdateVineAttachmentsAfterNeighborChange_7447f8_hook 0x7447f8u
#define SEAM_RuntimeSection_UpdateVineAttachmentsAfterNeighborChange_7447f8_resume 0x744814u
#define SEAM_FeatureSection_Clay_hook 0x6a0664u
#define SEAM_FeatureSection_Clay_resume 0x6a0684u
#define SEAM_FeatureSection_LakeBoundary_hook 0x6a4a3cu
#define SEAM_FeatureSection_LakeBoundary_resume 0x6a4a58u
#define SEAM_FeatureSection_LakeFloor_hook 0x6a4d08u
#define SEAM_FeatureSection_LakeFloor_resume 0x6a4d24u
#define SEAM_FeatureSection_Sand_hook 0x6aafbcu
#define SEAM_FeatureSection_Sand_resume 0x6aafdcu
#define SEAM_FeatureSection_Melon_hook 0x6b37e4u
#define SEAM_FeatureSection_Melon_resume 0x6b37fcu
#define SEAM_FeatureSection_Pumpkin_hook 0x6cf768u
#define SEAM_FeatureSection_Pumpkin_resume 0x6cf784u
#define SEAM_FeatureSection_HellFire_hook 0x6d4c78u
#define SEAM_FeatureSection_HellFire_resume 0x6d4c94u
#define SEAM_FeatureSection_IcePatch_hook 0x6d5480u
#define SEAM_FeatureSection_IcePatch_resume 0x6d54a0u
#define SEAM_FeatureSection_BlockBlob_hook 0x6db6bcu
#define SEAM_FeatureSection_BlockBlob_resume 0x6db6d8u
#define SEAM_FeatureSection_FancyTree_hook 0x6def40u
#define SEAM_FeatureSection_FancyTree_resume 0x6def5cu
#define SEAM_FeatureSection_SwampTree_hook 0x6e476cu
#define SEAM_FeatureSection_SwampTree_resume 0x6e4784u
#define SEAM_FeatureSection_TallGrassFirst_hook 0x6e52a0u
#define SEAM_FeatureSection_TallGrassFirst_resume 0x6e52b8u
#define SEAM_FeatureSection_TallGrassSecond_hook 0x6e54e4u
#define SEAM_FeatureSection_TallGrassSecond_resume 0x6e54fcu
#define SEAM_FeatureSection_DesertWell_hook 0x6e8afcu
#define SEAM_FeatureSection_DesertWell_resume 0x6e8b18u
#define SEAM_FeatureSection_GroundBush_hook 0x6eaf0cu
#define SEAM_FeatureSection_GroundBush_resume 0x6eaf28u
#define SEAM_FeatureSection_StillLiquidNeighbor_hook 0x6ec0dcu
#define SEAM_FeatureSection_StillLiquidNeighbor_resume 0x6ec0f8u
#define SEAM_FeatureSection_StructureVolume_hook 0x270990u
#define SEAM_FeatureSection_StructureVolume_resume 0x2709a8u
#define SEAM_FeatureSection_ExtremeHills_hook 0x359468u
#define SEAM_FeatureSection_ExtremeHills_resume 0x359480u
#define SEAM_FeatureSection_LavaFlow_hook 0x36f944u
#define SEAM_FeatureSection_LavaFlow_resume 0x36f95cu
#define SEAM_FeatureSection_BoundaryWater_hook 0x3778a4u
#define SEAM_FeatureSection_BoundaryWater_resume 0x3778c4u
#define SEAM_FeatureSection_AboveMatching_hook 0x37a740u
#define SEAM_FeatureSection_AboveMatching_resume 0x37a75cu
#define SEAM_FeatureSection_EndGateway_hook 0x40fa3cu
#define SEAM_FeatureSection_EndGateway_resume 0x40fa58u
#define SEAM_FeatureSection_MansionChest_hook 0x440e78u
#define SEAM_FeatureSection_MansionChest_resume 0x440e94u
#define SEAM_FeatureSection_EndPopulation_hook 0x46ccc0u
#define SEAM_FeatureSection_EndPopulation_resume 0x46ccdcu
#define SEAM_FeatureSection_LiquidReplace_hook 0x69584cu
#define SEAM_FeatureSection_LiquidReplace_resume 0x695864u
#define SEAM_FeatureSection_PumpkinSupport_hook 0x6b5dc8u
#define SEAM_FeatureSection_PumpkinSupport_resume 0x6b5de4u
#define SEAM_MegaTree_clearanceSectionPresent 0x006D5F24u
#define SEAM_MegaTree_clearanceSectionMissing 0x006D5FE0u
#define SEAM_BlockSource_setBlockMutation_sectionAbsent 0x00176D08u
#define SEAM_BlockSource_setBlockMutation_sectionPresent 0x00176E3Cu
#define SEAM_BlockSource_setBlockMutation_sectionMissing 0x00176F74u
#define SEAM_BlockSource_generateUnloadedChunkAABB 0x00178E44u
#define SEAM_AchievementManager_getInstance 0x00228EB8u
#define SEAM_Overworld_ctor_heightHook 0x002D4314u
#define SEAM_Overworld_ctor_heightResume 0x002D431Cu
#define SEAM_TheEndDimension_ctor_heightHook 0x002E4494u
#define SEAM_TheEndDimension_ctor_heightResume 0x002E449Cu
#define SEAM_TheEndDimension_ctor_seaLevelHook 0x002E4704u
#define SEAM_TheEndDimension_ctor_seaLevelResume 0x002E470Cu
#define SEAM_GameHeap_allocDefault 0x002FEEB0u
#define SEAM_Runtime_breakHandlerThunk 0x002FF1DCu
#define SEAM_gstd_fastMemcpy 0x003001D0u
#define SEAM_PendingTick_execute_sectionHook 0x00350BCCu
#define SEAM_PendingTick_execute_sectionPresent 0x00350BF4u
#define SEAM_PendingTick_execute_sectionMissing 0x00350CCCu
#define SEAM_DirtyTicksCounter_max 0x003568A4u
#define SEAM_DirtyTicksCounter_constructor 0x003568F4u
#define SEAM_DirtyTicksCounter_operatorPlusPlus 0x00356904u
#define SEAM_SubChunkRelighter_createSubChunk 0x00383E8Cu
#define SEAM_SubChunkRelighter_getLightPair 0x00384900u
#define SEAM_SubChunkRelighter_initializeNeighborhood 0x00384F20u
#define SEAM_SubChunkRelighter_propagateToSixNeighbors 0x00384128u
#define SEAM_ChunkSource_decorationGenerateCall 0x004A738Cu
#define SEAM_ChunkSource_decorationHeightResetCall 0x004A73A0u
/* RandomLevelSource::postProcess (0x00375F34) phases and their call sites */
#define SEAM_LakeFeature_place 0x006A4530u
#define SEAM_LargeFeature_apply 0x001D4EF8u
#define SEAM_StructureFeature_postProcessPieces 0x003446B0u
/* eight attempts at x+8+rand(16), rand(128), z+8+rand(16), the MCPE postProcess dungeon loop */
#define SEAM_MonsterRoomFeature_place 0x006F7630u
#define SEAM_RandomLevelSource_activateChunkBoundaryWater 0x00377408u
#define SEAM_ScheduledBlockTickQueue_readiness 0x00350EB8u
#define SEAM_ScheduledBlockTickQueue_afterReadiness 0x00350EC0u
#define SEAM_ScheduledBlockTickQueue_drainAllTicks 0x00350D80u
#define SEAM_RandomLevelSource_postProcess_lakeCall0 0x003762D0u
#define SEAM_RandomLevelSource_postProcess_lakeCall1 0x00376480u
#define SEAM_RandomLevelSource_postProcess_structureStartCall0 0x003764A0u
#define SEAM_RandomLevelSource_postProcess_structureStartCall1 0x003764D0u
#define SEAM_RandomLevelSource_postProcess_structureStartCall2 0x003764F4u
#define SEAM_RandomLevelSource_postProcess_structureStartCall3 0x00376518u
#define SEAM_RandomLevelSource_postProcess_structureStartCall4 0x0037653Cu
#define SEAM_RandomLevelSource_postProcess_structureStartCall5 0x00376560u
#define SEAM_RandomLevelSource_postProcess_structurePiecesCall0 0x00376614u
#define SEAM_RandomLevelSource_postProcess_structurePiecesCall1 0x00376658u
#define SEAM_RandomLevelSource_postProcess_structurePiecesCall2 0x00376688u
#define SEAM_RandomLevelSource_postProcess_structurePiecesCall3 0x003766B4u
#define SEAM_RandomLevelSource_postProcess_structurePiecesCall4 0x003766E0u
#define SEAM_RandomLevelSource_postProcess_structurePiecesCall5 0x0037670Cu
#define SEAM_RandomLevelSource_postProcess_dungeonCall 0x003767A4u
/* blx r12: Biome vtable +0x4C decorate(biome, source, random, origin, legacy flag on the stack) */
#define SEAM_RandomLevelSource_postProcess_biomeDecorateCall 0x003768FCu
#define SEAM_RandomLevelSource_postProcess_boundaryWaterCall 0x00376914u
#define SEAM_RandomLevelSource_postProcess_tickDrainCall 0x00376950u
/* BiomeDecorator::decorate and JungleBiome::decorate feature calls use vtable +0x08 place; the first site also calls
   decorateOres */
#define SEAM_BiomeDecorator_decorate_oresCall 0x0024CC9Cu
#define SEAM_BiomeDecorator_decorate_placeCall0 0x0024CD20u
#define SEAM_BiomeDecorator_decorate_placeCall1 0x0024CDB8u
#define SEAM_BiomeDecorator_decorate_placeCall2 0x0024CE4Cu
#define SEAM_BiomeDecorator_decorate_treeCall 0x0024CFD4u
#define SEAM_BiomeDecorator_decorate_placeCall3 0x0024D11Cu
#define SEAM_BiomeDecorator_decorate_placeCall4 0x0024D324u
#define SEAM_BiomeDecorator_decorate_placeCall5 0x0024D404u
#define SEAM_BiomeDecorator_decorate_placeCall6 0x0024D538u
#define SEAM_BiomeDecorator_decorate_placeCall7 0x0024D604u
#define SEAM_BiomeDecorator_decorate_placeCall8 0x0024D6A4u
#define SEAM_BiomeDecorator_decorate_placeCall9 0x0024D750u
#define SEAM_BiomeDecorator_decorate_placeCall10 0x0024D7F0u
#define SEAM_BiomeDecorator_decorate_placeCall11 0x0024D8B4u
#define SEAM_BiomeDecorator_decorate_placeCall12 0x0024D950u
#define SEAM_BiomeDecorator_decorate_placeCall13 0x0024D9F8u
#define SEAM_BiomeDecorator_decorate_placeCall14 0x0024DAC0u
#define SEAM_BiomeDecorator_decorate_placeCall15 0x0024DB9Cu
#define SEAM_BiomeDecorator_decorate_placeCall16 0x0024DC34u
/* after each tree: TallGrassFeature::placeWithSpread(feature, source, origin, random, 23, 3) */
#define SEAM_BiomeDecorator_decorate_treeGrassCall 0x0024D08Cu
#define SEAM_TallGrassFeature_placeWithSpread 0x006E51B0u
/* FlowerFeature::place(feature, source, origin, flower block word, random) */
#define SEAM_BiomeDecorator_decorate_flowerCall 0x0024D270u
#define SEAM_FlowerFeature_place 0x006BF670u
/* feature::_setBlock and its tree twin: setBlockStateDiscardOldState(source, position, block, 3, actor) */
#define SEAM_Feature_setBlock 0x0072B878u
#define SEAM_Feature_setTreeBlock 0x0072B834u
#define SEAM_JungleBiome_decorate_placeCall0 0x00191FE4u
#define SEAM_JungleBiome_decorate_vinesCall 0x00192044u
#define SEAM_VinesFeature_place 0x006B9C0Cu
#define SEAM_VineBlock_canPlaceOnFace 0x00745510u
#define SEAM_Block_getBlockStateDescriptor 0x0071E104u
#define SEAM_Block_mVine 0x00A348D4u
#define SEAM_Block_mInvisibleBedrock 0x00A348A8u
#define SEAM_WorldgenThreadContext_getOrCreate 0x007D8958u
#define SEAM_LargeFeature_contextCaptureHook 0x001D4F20u
#define SEAM_LargeFeature_contextCaptureResume 0x001D4F28u
#define SEAM_LargeFeature_loopContextHook 0x001D4FF0u
#define SEAM_LargeFeature_loopContextResume 0x001D500Cu
#define SEAM_LargeFeature_callbackReturn 0x001D5098u
#define SEAM_StructureFeature_contextLookupCall 0x00344490u
#define SEAM_StructureFeature_generateAndCache 0x00344444u
#define SEAM_StructureFeature_isFeatureChunk 0x00344988u
/* blx r12 to vtable +0x1C (isFeatureChunk) inside generateAndCache, with the config word at [SP] */
#define SEAM_StructureFeature_generateAndCache_testCall 0x003444B0u
/* (random, regionX, regionZ, salt, worldgen context): seed = context+0x30 + salt + regionX*a + regionZ*b */
#define SEAM_StructureRandom_seedFromRegion 0x00344E94u
/* stronghold derived test: three fixed positions under the feature mutex, then the far-region roll 0x0037EBF0 */
#define SEAM_StrongholdFeature_isFeatureChunk 0x0037EB4Cu
#define SEAM_StrongholdFeature_generatePositions 0x0037DC80u
#define SEAM_Random_nextUInt 0x0061E2A8u
#define SEAM_Random_constructLazy 0x0061EA40u
#define SEAM_Random_nextFloat 0x0061E880u
#define SEAM_PlatformRandom_generateSeed32 0x005C89FCu
#define SEAM_Mth_sineTable 0x00AC7A84u
#define SEAM_Map_mansionBoundsHook 0x005C63F8u
#define SEAM_Map_mansionBoundsResume 0x005C6400u
#define SEAM_Map_mansionOutside 0x005C6454u
#define SEAM_Map_mansionStoreVisibility 0x005C6458u
#define SEAM_Map_strongholdBoundsHook 0x005C65CCu
#define SEAM_Map_strongholdBoundsResume 0x005C65D4u
#define SEAM_Map_strongholdOutside 0x005C6628u
#define SEAM_Map_strongholdStoreVisibility 0x005C662Cu
#define SEAM_WoodlandMansionFeature_isFeatureChunk 0x004572ECu
/* (int out[2], feature, const int chunk[2]): floor(chunk / spacing) in float, as the far-region test uses */
#define SEAM_StrongholdFeature_regionOf 0x0037E4C8u
/* (u32 out[3] {valid byte, x, z}, feature, worldgen context, const int center[2]) */
#define SEAM_StrongholdFeature_rollRegion 0x0037E268u
#define SEAM_StrongholdFeature_rollRadiusHook 0x0037E2A8u
#define SEAM_StrongholdFeature_rollRadiusResume 0x0037E2B0u
#define SEAM_StrongholdFeature_rollRadiusReject 0x0037E484u
#define SEAM_Random_nextIntBound 0x0061E680u
#define SEAM_MineshaftFeature_isFeatureChunk 0x0032AC60u
#define SEAM_VillageFeature_isFeatureChunk 0x002B9E00u
#define SEAM_MonumentFeature_isFeatureChunk 0x003F7B58u
#define SEAM_ScatteredFeature_isFeatureChunk 0x004983ECu
#define SEAM_LargeFeature_callbackSetup 0x001D5074u
#define SEAM_SubChunkRelighter_drainPropagationQueue 0x00383E4Cu
#define SEAM_SubChunkRelighter_destroy 0x003854A8u
#define SEAM_LevelChunk_generateOriginalLightingForSubChunk 0x0015B2D0u
#define SEAM_Block_mLightEmission 0x00B10A3Cu
#define SEAM_SubChunkRelighter_ctor_sectionHook 0x00385308u
#define SEAM_SubChunkRelighter_ctor_sectionLoop 0x00385310u
#define SEAM_SubChunkRelighter_ctor_sectionMissing 0x003853ACu
#define SEAM_LevelRendererPlayer_levelEvent 0x003C9FE8u
#define SEAM_Player_sendContinueDestroyAction 0x005FEE1Cu
#define SEAM_Minecraft_getGameMode 0x00124B88u
#define SEAM_GameMode_getDestroyRate 0x0064FB74u
#define SEAM_LevelRendererPlayer_updateDestroyProgress 0x003CE7F8u
#define SEAM_LevelRendererPlayer_addDestroyBlock 0x003CCB3Cu
#define SEAM_LevelRendererPlayer_removeDestroyBlock 0x003CDC58u
#define SEAM_LevelBuilder_onBlockChanged 0x001D5A38u
#define SEAM_RenderChunkBuilder_classifyBlocks 0x003A556Cu
#define SEAM_RenderChunk_rebuild 0x001A73ACu /* section mesh job body: setup, classify, tessellate, visibility */
#define SEAM_VisibilityExtimator_computeVisibleFacePairs 0x003E3E28u
#define SEAM_RenderChunk_rebuildGrassColorsCall                           \
    0x003A6548u /* bl BiomeColor__GenerateRegion in CRenderChunk__rebuild \
                 */
#define SEAM_RenderChunkBuilder_tessellateLayers 0x003A5CB0u
#define SEAM_LevelChunk_serializeStorage_capacityHook 0x0041A858u
#define SEAM_LevelChunk_serializeStorage_capacityResume 0x0041A860u
#define SEAM_AchievementManager_unlock 0x0042BFD0u
#define SEAM_AchievementManager_sessionGate 0x0042BFE8u
#define SEAM_AchievementManager_sessionGateResume 0x0042BFF0u
#define SEAM_AchievementManager_worldEligibilityCall 0x0042BFFCu
#define SEAM_RuntimeLightingManager_add_chunkHook 0x004524B0u
#define SEAM_RuntimeLightingManager_add_chunkResume 0x0045274Cu
#define SEAM_RuntimeLightingManager_process_sectionLoop 0x00452B18u
#define SEAM_RuntimeLightingManager_process_sectionCountHook 0x00452E2Cu
#define SEAM_RuntimeLightingManager_process_sectionCountResume 0x00452E34u
#define SEAM_RuntimeLightingManager_empty_sectionLoop 0x00453900u
#define SEAM_RuntimeLightingManager_empty_sectionCountHook 0x00453924u
#define SEAM_RuntimeLightingManager_empty_sectionCountResume 0x0045392Cu
#define SEAM_RuntimeLightingManager_ctor 0x00453C08u
#define SEAM_RuntimeLightingManager_destruct 0x00453EA8u
#define SEAM_RuntimeLightingManager_queueBlockForRelighting 0x004523E4u /* manager, BlockPos */
#define SEAM_Seasons_postProcess_snapshotRangeHook 0x00641244u
#define SEAM_Seasons_postProcess_snapshotRangeResume 0x0064124Cu
#define SEAM_Seasons_postProcess_restoreRangeHook 0x0064160Cu
#define SEAM_Seasons_postProcess_restoreRangeResume 0x00641614u
#define SEAM_Seasons_postProcess_restoreSectionHook 0x0064164Cu
#define SEAM_Seasons_postProcess_restoreSectionResume 0x00641654u
#define SEAM_Particle_generateVertexOffsets_cameraPositionLiteral 0x0065D23Cu
#define SEAM_Particle_generateVertexOffsets_radiansToIndexLiteral 0x0065D240u
#define SEAM_Particle_generateVertexOffsets_sineTableLiteral 0x0065D248u
#define SEAM_LevelChunk_deserializeSubChunk_rangeHook 0x006619BCu
#define SEAM_LevelChunk_deserializeSubChunk_rangeResume 0x006619C4u
#define SEAM_SubChunk_setLightingByte 0x00661BC8u
#define SEAM_LevelChunk_needsSaving 0x00695B14u
#define SEAM_LevelChunk_getBlockData 0x00695C84u
#define SEAM_LevelChunk_getSerializedSubChunkCount_countHook 0x006964E8u
#define SEAM_LevelChunk_getSerializedSubChunkCount_countResume 0x006964F0u
#define SEAM_LevelChunk_getSerializedSubChunkCount_rangeHook 0x00696510u
#define SEAM_LevelChunk_getSerializedSubChunkCount_rangeResume 0x00696518u
#define SEAM_LevelChunk_serializeSubChunks_countHook 0x00696558u
#define SEAM_LevelChunk_serializeSubChunks_countResume 0x00696560u
#define SEAM_LevelChunk_serializeSubChunks_pruneHook 0x00696580u
#define SEAM_LevelChunk_serializeSubChunks_pruneResume 0x00696588u
#define SEAM_LevelChunk_serializeSubChunks_rangeHook 0x006965D0u
#define SEAM_LevelChunk_serializeSubChunks_rangeResume 0x006965D8u
#define SEAM_LevelChunk_getBlockIdAtPackedPos 0x00696674u
#define SEAM_PerlinNoise_getRegion_improvedNoiseCall 0x006A8444u
#define SEAM_PerlinNoise_getRegion2D 0x006A82F0u
#define SEAM_PerlinNoise_getRegion3D 0x006A8358u
#define SEAM_RandomLevelSource_getHeights 0x00375A64u
#define SEAM_RandomLevelSource_prepareHeights 0x00376C1Cu
/* overworld generator vtable: slot 0 destruct 0x00378694, slot 6 loadChunk = generateChunkTerrain 0x00377AC4 */
#define SEAM_RandomLevelSource_vtable 0x009B81BCu
#define SEAM_RandomLevelSource_applyBiomeSurfaceRules 0x00376A74u
#define SEAM_LargeCaveFeature_applyAcrossNeighborChunks 0x00320610u
#define SEAM_LargeCaveFeature_addFeature 0x00320300u
#define SEAM_LargeCaveFeature_addTunnel 0x003207C0u
/* BiomeSource: raw 1:4 layer at +4 (owner +8), voronoi layer at +0xC (owner +0x10) */
#define SEAM_BiomeSource_fillBiomeData 0x0069D5B4u
/* blx r12: voronoi zoom parent getArea(parent, data, (x - 2) >> 2, (z - 2) >> 2, width / 4 + 2, height / 4 + 2) */
#define SEAM_VoronoiZoomLayer_getArea_parentCall 0x001B98D0u
#define SEAM_Biome_getByIdOrFallback 0x0059FC7Cu
#define SEAM_Biome_fallbackPointer 0x00A34630u /* biome * passed to getByIdOrFallback by fillRawBiomeData */
/* the two CLargeCaveFeature::addFeature calls to addTunnel */
#define SEAM_LargeCaveFeature_addFeature_tunnelCall0 0x00320520u
#define SEAM_LargeCaveFeature_addFeature_tunnelCall1 0x003205A4u
/* float sine and cosine through VFP s0, Unicorn: 0x00124F94(0.5) = 0.4794255, 0x00124E1C(0.5) = 0.8775826 */
#define SEAM_Math_sinf 0x00124F94u
#define SEAM_Math_cosf 0x00124E1Cu
/* generateChunkTerrain phase calls: biome fill (worldgen context vtable +8) and prepareHeights (vtable +0x58) are
   BLX r12 */
#define SEAM_OverworldGenerator_generateChunkTerrain_biomeCall 0x00377BD0u
#define SEAM_OverworldGenerator_generateChunkTerrain_heightsCall 0x00377BE8u
#define SEAM_OverworldGenerator_generateChunkTerrain_surfaceCall 0x00377C00u
#define SEAM_OverworldGenerator_generateChunkTerrain_cavesCall 0x00377C30u
#define SEAM_OverworldGenerator_generateChunkTerrain_blockIdsCall 0x00377C50u
#define SEAM_OverworldGenerator_generateChunkTerrain_blockDataCall 0x00377C80u
#define SEAM_OverworldGenerator_generateChunkTerrain_heightMapCall 0x00377C8Cu
#define SEAM_ThreadLocal_Random_getLocal 0x007D8958u /* biome-source call in prepareHeights */
#define SEAM_SimplexNoise_sample2D 0x006B6AD8u
#define SEAM_SimplexNoise_getValue3D 0x006B6D8Cu
#define SEAM_Block_isType 0x0071F980u
#define SEAM_BlockPos_randomFloat 0x007319F0u
#define SEAM_SubChunk_getLightingByte 0x007346DCu
#define SEAM_RuntimeLightingManager_destroyRange_countHook 0x0081408Cu
#define SEAM_RuntimeLightingManager_destroyRange_countResume 0x00814094u
#define SEAM_RuntimeLightingManager_destroyOne_countHook 0x00814610u
#define SEAM_RuntimeLightingManager_destroyOne_countResume 0x00814618u
#define SEAM_RuntimeLightingManager_levelChunksToLight_copyTree 0x008147F0u
#define SEAM_RuntimeLightingManager_destroyAll_countHook 0x00814968u
#define SEAM_RuntimeLightingManager_destroyAll_countResume 0x00814970u
#define SEAM_RuntimeLightingManager_levelChunksToLight_insertNode 0x00814988u
#define SEAM_RuntimeLightingManager_insertNode_allocationResume 0x00814A7Cu
#define SEAM_LevelLightWorkVector_copyConstruct 0x008F1F88u
#define SEAM_SubChunkRelighter_defaultLightingByte 0x00989D32u
#define SEAM_BlockID_air 0x00A34724u
#define SEAM_Light_maxLight 0x00A34725u
#define SEAM_FullBlock_outOfRangeId 0x00A34729u
#define SEAM_FullBlock_outOfRangeData 0x00A3472Au
#define SEAM_Block_mGlass 0x00A34770u
#define SEAM_Block_mIce 0x00A349D0u
#define SEAM_Block_mLightBlock 0x00B1093Cu

#define SEAM_LevelChunk_getBlockExtraData 0x001589A0u
#define SEAM_LevelChunk_getBlockExtraData_heightHook 0x001589C0u
#define SEAM_LevelChunk_getBlockExtraData_heightResume 0x001589C8u
#define SEAM_LevelChunk_getBlockExtraData_keyHook 0x00158A18u
#define SEAM_LevelChunk_getBlockExtraData_keyResume 0x00158A20u
#define SEAM_LevelChunk_setBlockExtraData 0x00158B54u
#define SEAM_LevelChunk_setBlockExtraData_heightHook 0x00158B74u
#define SEAM_LevelChunk_setBlockExtraData_heightResume 0x00158B7Cu
#define SEAM_LevelChunk_setBlockExtraData_keyHook 0x00158BC8u
#define SEAM_LevelChunk_setBlockExtraData_keyResume 0x00158BD0u
#define SEAM_LevelChunk_deserializeStorage_extraKeyHook 0x0015B1F0u
#define SEAM_LevelChunk_deserializeStorage_extraKeyResume 0x0015B1F8u
#define SEAM_LegacyChunkStorage_load_extraDataCall 0x0039F5CCu
#define SEAM_LevelChunk_serializeStorage_versionHook 0x0041A848u
#define SEAM_LevelChunk_serializeStorage_versionResume 0x0041A850u
#define SEAM_LevelChunk_blockExtraDataMap_findOrInsert 0x008E3570u

/* == Old 3DS MC3DS v9408 profile == */
#define SEAM_Old3DS_systemHeapMainArenaReservation 0x001055E4u
#define SEAM_Process_startupHeapCall 0x0010000Cu
#define SEAM_Process_initializeHeaps 0x001055CCu
#define SEAM_Old3DS_startupPayloadBase 0x00461B40u
#define SEAM_Old3DS_systemHeapReservation 0x001055E8u
#define SEAM_Old3DS_systemHeapAllocation 0x001055F0u
#define SEAM_Old3DS_graphicsHeapAllocation 0x00105754u
#define SEAM_Old3DS_graphicsHeapCapacity 0x001057B8u
#define SEAM_Old3DS_backgroundWorkerProcessor 0x0011A57Cu
#define SEAM_Old3DS_initializationWorkerProcessor 0x0022D374u
#define SEAM_Old3DS_controllerConnectionCheck 0x0010B6BCu
#define SEAM_Old3DS_residentChunkRadius 0x003266CCu
#define SEAM_Old3DS_mapUpdateRadius 0x0072C498u
#define SEAM_Old3DS_neighborEntityLoopEnd 0x001E759Cu
#define SEAM_Old3DS_visibleEntityLoopEnd 0x003C74BCu
#define SEAM_Old3DS_chunkShuffleLoopEnd 0x005CDE28u
#define SEAM_Old3DS_chunkLoadingLoopEnd 0x00607480u
#define SEAM_Old3DS_chunkLoadingStageCount 0x001999ACu
#define SEAM_Old3DS_chunkLoadingReadyThreshold 0x00199BB4u
#define SEAM_Old3DS_localChunkTransitionThreshold 0x001E8D7Cu
#define SEAM_Old3DS_peerChunkTransitionThreshold 0x001E8D8Cu
#define SEAM_Old3DS_renderDistanceChoice1 0x0091AA64u
#define SEAM_Old3DS_renderDistanceChoice2 0x0091AA68u
#define SEAM_Old3DS_renderDistanceChoice3 0x0091AA6Cu
#define SEAM_Old3DS_chunkLoadingProgressDivisor 0x00199D6Cu
#define SEAM_Old3DS_compactChunkCoordinate1 0x007BBD18u
#define SEAM_Old3DS_compactChunkCoordinate2 0x007BBD54u
#define SEAM_Old3DS_compactChunkCoordinate3 0x007BBD58u
#define SEAM_Old3DS_compactChunkCoordinate4 0x007BBD64u
#define SEAM_Old3DS_compactChunkCoordinate5 0x007BBD70u
#define SEAM_Old3DS_compactChunkCoordinate6 0x007BBD7Cu
#define SEAM_Old3DS_compactChunkCoordinate7 0x007BBD88u
#define SEAM_Old3DS_compactChunkCoordinate8 0x007BBD94u
#define SEAM_Old3DS_compactChunkCoordinate9 0x007BBDA0u
#define SEAM_Old3DS_compactChunkCoordinate10 0x007BBDACu
#define SEAM_Old3DS_compactChunkCoordinate11 0x007BBDB0u
#define SEAM_Old3DS_compactChunkCoordinate12 0x007BBDBCu
#define SEAM_Old3DS_compactChunkCoordinate13 0x007BBDC8u
#define SEAM_Old3DS_compactChunkCoordinate14 0x007BBDD4u
#define SEAM_Old3DS_compactChunkCoordinate15 0x007BBDE0u
#define SEAM_Old3DS_compactChunkCoordinate16 0x007BBDECu
#define SEAM_Old3DS_compactChunkCoordinate17 0x007BBDF8u
#define SEAM_Old3DS_compactChunkCoordinate18 0x007BBE04u
#define SEAM_Old3DS_compactChunkCoordinate19 0x007BBE10u
#define SEAM_Old3DS_compactChunkCoordinate20 0x007BBE1Cu
#define SEAM_Old3DS_compactChunkCoordinate21 0x007BBE20u
#define SEAM_Old3DS_compactChunkCoordinate22 0x007BBE2Cu
#define SEAM_Old3DS_compactChunkCoordinate23 0x007BBE38u
#define SEAM_Old3DS_compactChunkCoordinate24 0x007BBE44u
#define SEAM_Old3DS_compactChunkConsumer1 0x001E76D4u
#define SEAM_Old3DS_compactChunkConsumer2 0x003C7748u
#define SEAM_Old3DS_compactChunkConsumer3 0x005CE360u
#define SEAM_Old3DS_compactChunkConsumer4 0x006076C4u
#define SEAM_Old3DS_transparentLeavesDefault 0x00630D98u
#define SEAM_Old3DS_fancyGraphicsDefault 0x00630D9Cu
#define SEAM_Old3DS_fancySkiesDefault 0x00630DA0u
#define SEAM_Old3DS_ignoreSavedFancyGraphics 0x00633314u
#define SEAM_Old3DS_ignoreSavedTransparentLeaves 0x00633338u
#define SEAM_Old3DS_ignoreSavedFancySkies 0x0063335Cu
#define SEAM_Old3DS_bindGameplayUseToB 0x004A3D64u
#define SEAM_Old3DS_bindGameplayDropToSyntheticL 0x004A22B4u
#define SEAM_InputPlatform_sampleCall 0x001080FCu /* (input, controller), before anything acts on the buttons */
#define SEAM_InputPlatform_sample 0x0010B4DCu
#define SEAM_InputPlatform_old3dsHook 0x00108120u
#define SEAM_InputPlatform_updateGamepad 0x00107F30u
#define SEAM_InputPlatform_old3dsResume 0x00108128u
#define SEAM_InputPlatform_extraPadHook 0x0010B6BCu
#define SEAM_InputPlatform_extraPadResume 0x0010B6F4u
#define SEAM_InputPlatform_accessoryShutdownHook 0x0010BCD4u
#define SEAM_InputPlatform_accessoryShutdownResume 0x0010BCD8u
#define SEAM_Accessory_getStatus 0x00112E94u      /* connection status, where 2 is a failed link */
#define SEAM_Accessory_isStreaming 0x0011BFBCu    /* nonzero while IR streaming is active */
#define SEAM_Accessory_startStreaming 0x00112DA8u /* (0, period), negative result on failure */
#define SEAM_Accessory_stopStreaming 0x00112D68u
#define SEAM_Accessory_initializedFlag 0x00A35742u /* byte set once the IR accessory service is initialized */
#define SEAM_ChunkOffsets_initializerLiteral 0x007BBF24u
#define SEAM_ClientInstance_particleTickCall 0x0025224Cu
#define SEAM_ClientInstance_particleTickResume 0x00252254u
#define SEAM_ParticleEngine_tick 0x0027FD48u
#define SEAM_LevelRendererCamera_renderEntityCall \
    0x003C56FCu /* renderQueuedEntities: BL renderEntityAtPosition(dispatcher, entity, a) */
#define SEAM_BlockEntityRenderDispatcher_getCameraPosition 0x00494774u /* returns Vec3 in s0-s2 */
#define SEAM_EntityRenderDispatcher_renderEntityAtPosition 0x00448F10u
#define SEAM_ParticleEngine_acquireParticle 0x002813ECu /* engine, type, pos, velocity, data. null when capped */
#define SEAM_ParticleEngine_renderParticleCall 0x0027FC44u
#define SEAM_ParticleEngine_textureKeyCall 0x00281504u
#define SEAM_CachedTextureGroupEntry_get 0x00714744u
#define SEAM_Entity_getVariant 0x007234F4u
#define SEAM_VillagerRenderer_ctor 0x0034A76Cu
#define SEAM_ZombieVillagerRenderer_ctor 0x00456B18u
#define SEAM_EntityRenderDispatcher_villagerCtorCall 0x00446EB8u
#define SEAM_EntityRenderDispatcher_zombieVillagerCtorCall 0x004474F8u
#define SEAM_VillagerRenderer_professionCall 0x0034A6CCu
#define SEAM_VillagerRenderer_professionLimit 0x0034A6D0u
#define SEAM_ZombieVillagerRenderer_colorProfessionCall 0x004569A4u
#define SEAM_ZombieVillagerRenderer_textureProfessionCall 0x00456A64u
#define SEAM_TexturePtr_copyCtor 0x004F068Cu
#define SEAM_TexturePtr_reset 0x004F0780u
#define SEAM_Particle_renderCameraPosition 0x00AC1E48u /* data: camera position shared by particle render passes */
#define SEAM_WeatherRenderer_render 0x002E6D40u
#define SEAM_WeatherRenderer_densityHook 0x002E6DD8u
#define SEAM_WeatherRenderer_densityResume 0x002E6DE0u
#define SEAM_LevelRendererCamera_splashDensityHook 0x003C8B78u
#define SEAM_LevelRendererCamera_splashDensityResume 0x003C8B80u
#define SEAM_Options_getFancySkies 0x0072D78Cu
#define SEAM_LevelRendererCamera_weatherParticleCall 0x003C8FB0u
#define SEAM_LevelRendererCamera_renderSky 0x003C8FD4u /* (camera, yaw, partial tick) */
#define SEAM_LevelRendererCamera_renderSkyCall 0x003C4BD4u
#define SEAM_Level_addParticle 0x005C55F4u
#define SEAM_MaterialSampler_createCall 0x004F98B0u
#define SEAM_GdTextureStage_createSamplerState 0x004B1924u
#define SEAM_SamplerState3DS_compareCall 0x007157D8u
#define SEAM_SamplerState_descriptorsDiffer 0x00716FC8u
#define SEAM_GdTextureStage_samplerBindings                                   \
    0x00B32478u /* data: three bound samplers followed by the default sampler \
                 */
#define SEAM_RenderMaterialGroup_reload 0x00500C7Cu
#define SEAM_MinecraftGame_reloadGraphicsMaterials 0x0022644Cu
#define SEAM_MinecraftGame_loadMaterialResources 0x00226D6Cu
#define SEAM_ClientInstance_update 0x002523B4u /* main thread, every frame. calls Minecraft::update */
#define SEAM_ParticleEngine_pickupTick 0x0027FF08u
#define SEAM_ParticleEngine_tickFinish 0x00280000u
#define SEAM_ContainerScreen_menuCancelHook 0x003AE7A4u
#define SEAM_ContainerScreen_cancelCallback 0x003AF078u
#define SEAM_ContainerScreen_cancelPressBranch 0x003AF084u
#define SEAM_CraftingScreen_cancelPressBranch 0x002543D4u
#define SEAM_ContainerInventoryScreen_cancelPressBranch 0x0042E95Cu
#define SEAM_CreativeInventoryScreen_cancelPressBranch 0x0045A914u
#define SEAM_WorkerPool_budgetExhausted 0x0016FC0Cu
#define SEAM_WorkerPool_budgetExhaustedResume 0x0016FC14u
#define SEAM_ChunkSource_decorationPriorityHook 0x0017EDFCu
#define SEAM_ChunkSource_decorationPriorityResume 0x0017EE04u
#define SEAM_ChunkSource_lightingPriorityHook 0x0017D3D4u
#define SEAM_ChunkSource_lightingPriorityResume 0x0017D3DCu
#define SEAM_LevelBuilder_unpublishedUncachedHook 0x001D73F4u
#define SEAM_LevelBuilder_unpublishedUncachedResume 0x001D73FCu
#define SEAM_LevelBuilder_unpublishedDirtyHook 0x001D79E0u
#define SEAM_LevelBuilder_unpublishedDirtyResume 0x001D79E8u
#define SEAM_LevelBuilder_unpublishedPendingHook 0x001D7A38u
#define SEAM_LevelBuilder_unpublishedPendingResume 0x001D7A40u
#define SEAM_LevelBuilder_visibilityNeighbors 0x001D7AF0u
#define SEAM_LevelBuilder_traversalCall 0x001D6C3Cu
#define SEAM_LevelBuilder_scheduleChunksForBuildAndCull 0x001D6CACu
#define SEAM_LevelBuilder_checkAreaCall 0x001D587Cu
#define SEAM_LevelBuilder_uncachedLookupCall 0x001D7374u
#define SEAM_LevelBuilder_cachedLookupCall 0x001D75E8u
#define SEAM_LevelBuilder_drawLookupCall 0x001D7A68u
#define SEAM_LevelRendererCamera_getRenderChunk 0x003C6C5Cu
#define SEAM_BlockSource_hasChunksInBounds 0x00175294u
#define SEAM_LevelBuilder_loadedHeightCall 0x001D58C0u
#define SEAM_BlockSource_getLoadedHeight 0x00178910u
#define SEAM_LevelBuilder_immediateReclaimCall 0x001D5450u
#define SEAM_LevelBuilder_traversalReclaimCall 0x001D8040u
#define SEAM_LevelBuilder_reclaimMeshes 0x001D80D8u
#define SEAM_RenderMemory_getInstance 0x00432C40u
#define SEAM_RenderMemory_getFreeVertices 0x00432B70u
#define SEAM_RenderDevice_tessellatorVertexLimit 0x004F92FCu
#define SEAM_ChunkSource_availableStateHook 0x0017E814u
#define SEAM_ChunkSource_availableStateResume 0x0017E81Cu
#define SEAM_ChunkSource_unavailableChunk 0x0017E830u
#define SEAM_ChunkSource_decorationJob 0x004A72F8u /* state 2->3 task, zero retries postprocessing */
#define SEAM_ChunkSource_getOrLoadChunk 0x0017DCB0u
#define SEAM_ChunkSource_startPostProcessingContinuation 0x00499824u
#define SEAM_ChunkSource_decorationCompletionVtable 0x009C58B0u
#define SEAM_ChunkSource_decorationCompletionDestructor 0x004997E0u
#define SEAM_ChunkSource_getAvailableChunk 0x0017E804u
#define SEAM_ChunkSource_availableLookupResume 0x0017E80Cu
#define SEAM_MainChunkSource_vtable 0x009AFB28u
#define SEAM_ChunkSource_relightChunk 0x0017E948u        /* submits state-two decoration after neighborhood check */
#define SEAM_ChunkSource_startPostProcessing 0x0017CEF4u /* submits initial lighting for state four */
#define SEAM_MainChunkSource_cachedAcquireCall 0x002CC438u
#define SEAM_ChunkRefCount_grab 0x00206E10u
#define SEAM_ChunkRefCount_release 0x00206EE4u
#define SEAM_ChunkRefCount_release 0x00206EE4u
#define SEAM_Level_isPostProcessingEnabled 0x00720EACu
#define SEAM_gstd_this_thread_get_id 0x00123468u
#define SEAM_Game_mainThreadId 0x00A3596Cu /* global checked by MainChunkSource_requestChunk */
#define SEAM_BackgroundWorker_popAndDispatchJob 0x0010A38Cu
#define SEAM_BackgroundWorker_processOneJob 0x002E8F6Cu
#define SEAM_BackgroundWorker_completionDispatchCall 0x0010A4C4u
#define SEAM_BackgroundWorker_completionCleanupCall 0x0010A4DCu
#define SEAM_BackgroundWorker_executeTaskCall 0x001276E8u
#define SEAM_Minecraft_update 0x00681950u
#define SEAM_Minecraft_tickRealtime 0x00680E68u
#define SEAM_Minecraft_tickRealtime_networkFlushCall 0x00680EFCu
#define SEAM_Minecraft_tickRealtime_appTickCall 0x00680F14u
#define SEAM_NetworkHandler_flushOutputs 0x004D0850u
#define SEAM_Minecraft_worldTickDispatch 0x0018F748u /* network + Level dispatch called by update */
#define SEAM_Level_tick 0x005CDDE4u
#define SEAM_ServerLevel_tick 0x001A9340u /* constructor vtable 0099E5D0 +48 */
#define SEAM_ServerLevel_sharedTickCall 0x001A934Cu
#define SEAM_Level_tickPlayers_moveView 0x008CD714u
#define SEAM_Level_tickPlayers_tickWorld 0x008CD6E0u
#define SEAM_PlayerChunkSource_vtable 0x009B8008u
#define SEAM_PlayerChunkSource_constructor 0x00374224u /* : player, parent source, block radius */
#define SEAM_PlayerChunkSource_setRadius 0x00374178u   /* : updates radius and recenters the view */
#define SEAM_PlayerChunkSource_pendingRequestHook 0x0014AB8Cu
#define SEAM_PlayerChunkSource_pendingRequestResume 0x0014ABB4u
#define SEAM_PlayerChunkSource_processPendingChunkLoads 0x0014AA5Cu
#define SEAM_Player_moveView_pendingLoadsCall 0x00607040u
#define SEAM_PlayerChunkSource_centerAt 0x00373C58u /* MCPE 1.1.5 PlayerChunkSource::centerAt */
#define SEAM_PlayerChunkSource_destructor 0x00374280u
#define SEAM_ChunkSource_loadTaskQueueCall 0x0017E408u /* getOrLoadChunk's CBackgroundWorker::queue call */
#define SEAM_ChunkSource_loadTaskVtable 0x009C3790u
#define SEAM_ChunkSource_loadCompletionVtable 0x009C24D4u
#define SEAM_ChunkSource_loadCompletionDestructor 0x0044BC80u
#define SEAM_ChunkSource_cloneLoadCompletion 0x00708858u
#define SEAM_ChunkSource_loadCompletion 0x0044BCBCu /* completion slot 3. releases the mode-0 reference */
#define SEAM_BackgroundWorker_queue 0x0011A31Cu
#define SEAM_BackgroundWorker_start 0x0011A450u
#define SEAM_BackgroundWorker_destructor 0x001222D8u
#define SEAM_BackgroundWorker_threadStartCall 0x0011A59Cu /* async branch after core selection 0x0011A57C */
#define SEAM_BackgroundWorker_threadFailureCall 0x0011A5B0u
#define SEAM_Sdk_reportUnexpectedResult 0x001233F8u
#define SEAM_Sdk_allocateAndCreateThread 0x00129C3Cu     /* thread, record, entry, param, stack, SDK priority, core */
#define SEAM_WorkerPool_createWorker 0x00119430u         /* pool, name, async. appends to pool+0xE8 */
#define SEAM_WorkerPool_getNextWorkerInGroup 0x00106670u /* same entry as SEAM_FrameworkCallbackTable_getEntry */
#define SEAM_LevelBuilder_meshWorkerCall 0x001D6430u     /* queueRenderChunkRebuild worker choice. fp = urgent */
#define SEAM_WorkerPool_groups 0x00A32678u               /* -> 16-byte {cursor, begin, end, capacity} worker groups */
#define SEAM_Dimension_destructorListenerCall 0x0066F044u
#define SEAM_Level_removeBlockSourceListener 0x005C7FD4u
#define SEAM_LevelRenderer_nearChunkBuildMode 0x001D5990u
#define SEAM_SdkHeap_freeSearchHook 0x00123BD8u
#define SEAM_SdkHeap_freeSearchResume 0x00123BE0u
#define SEAM_SdkHeap_coalesceNext 0x00123C04u
#define SEAM_SdkHeap_coalescePrevious 0x00123C38u
#define SEAM_SdkHeap_aligned4Hook 0x0011256Cu
#define SEAM_SdkHeap_allocateFailed 0x00112670u
#define SEAM_SdkHeap_forwardSearch 0x00112578u
#define SEAM_SdkHeap_commitSelected 0x001125C8u
#define SEAM_Sdk_signedDivide64 0x00125EC4u
#define SEAM_Layer_nextRandomHook 0x005C3318u
#define SEAM_Layer_nextRandomContinue 0x005C3334u
#define SEAM_BiomeSource_colorRemainder 0x001C7E74u
#define SEAM_SubChunk_defaultLightingByte 0x00989BB8u
#define SEAM_LevelChunk_generateOriginalLighting 0x0015A960u
#define SEAM_ChunkSource_fireChunkLoaded 0x0017E590u
#define SEAM_BlockSource_fireBrightnessChanged 0x00178B70u
#define SEAM_Level_onChunkLoaded 0x005C6BB0u
#define SEAM_LevelChunk_runtimeRelightSubchunk 0x00159F8Cu
#define SEAM_BlockTessellatorCache_getLightColor 0x00408B50u
#define SEAM_BlockTessellator_shadeAmbient 0x0030A74Cu
#define SEAM_BlockTessellator_tessellateStandardBlock 0x002FA2C4u /* face mask, then shadeAmbient or shadeFlat */
#define SEAM_BlockTessellator_shadeFlat 0x003043B0u
#define SEAM_BlockTessellatorCache_reset 0x00408E54u
#define SEAM_BlockTessellatorCache_initializeAir 0x00408A78u
#define SEAM_BlockTessellatorCache_unresolvedBlock 0x00A321ECu
#define SEAM_BlockTessellatorCache_airBlock 0x00A3472Cu
#define SEAM_Light_notComputed 0x00A34727u
#define SEAM_BlockTessellator_shadePower 0x0074F618u
#define SEAM_BlockTessellator_flatBottomPowerCall 0x00304400u
#define SEAM_BlockTessellator_flatNorthPowerCall 0x00304418u
#define SEAM_BlockTessellator_flatWestPowerCall 0x00304430u
#define SEAM_RenderChunk_startRebuild 0x001A6428u
#define SEAM_Layer_initRandom 0x005C31CCu
#define SEAM_AddEdgeLayer_climateSeedHook 0x001BA950u
#define SEAM_AddEdgeLayer_climateSeedResume 0x001BA958u
#define SEAM_ChunkRecord_inflatePrepareHook 0x003DDE44u
#define SEAM_ChunkRecord_inflatePrepareResume 0x003DDE4Cu
#define SEAM_ChunkRecord_inflateCommitHook 0x003DDEACu
#define SEAM_ChunkRecord_inflateCommitResume 0x003DDEB4u
#define SEAM_ChunkRecord_inflateErrorHook 0x003DDE64u
#define SEAM_ChunkRecord_inflateErrorResume 0x003DDE6Cu

#define SEAM_AABB_centerAt 0x0052E178u
#define SEAM_AABB_clipAxisCollide 0x007192BCu
#define SEAM_AABB_clipCollide 0x00718A0Cu
#define SEAM_AABB_clipYCollide 0x00718F0Cu
#define SEAM_AABB_clipZCollide 0x00718F18u
#define SEAM_AABB_contains 0x0071A08Cu
#define SEAM_AABB_containsStrict 0x0071A104u
#define SEAM_AABB_ctorFloats 0x0052E428u
#define SEAM_AABB_ctorOffset 0x0071A330u
#define SEAM_AABB_ctorVec3 0x0052E1E4u
#define SEAM_AABB_distanceToSqrAABB 0x00718F60u
#define SEAM_AABB_distanceToSqrVec3 0x00718F24u
#define SEAM_AABB_expanded 0x007189A0u
#define SEAM_AABB_expandedClone_00719d90 0x00719D90u
#define SEAM_AABB_intersects 0x0071891Cu
#define SEAM_AABB_merge 0x00719DFCu
#define SEAM_AABB_set 0x0052DCA4u
#define SEAM_AABB_translatePreservingEmptyFlag 0x0071A1D0u
#define SEAM_AchievementManager_appendAchievement_A 0x008F080Cu
#define SEAM_AchievementToast_vtable 0x00996958u
#define SEAM_AmbientOcclusionCalculator_blend 0x004861D4u
#define SEAM_AmbientOcclusionCalculator_calculateFace \
    0x004862A8u /* CalculateBlockFaceAmbientOcclusion(ctx, face, keepAlpha) */
#define SEAM_AmbientOcclusionCalculator_initializeContext 0x00486EA8u /* ctx, BlockPos*, Block*, region cache */
#define SEAM_BlockPos_facingDirections 0x00B0B950u
#define SEAM_Block_defaultLocalBoundsAtPosition 0x0071E62Cu
#define SEAM_Block_defaultLocalBoundsFromData 0x0071E668u
#define SEAM_BlockTessellator_nestedBlockCallA 0x002EFC68u
#define SEAM_BlockTessellator_nestedBlockCallB 0x002F06D8u
#define SEAM_BaseCommandBlock_getName 0x006DB564u
#define SEAM_BaseCommandBlock_performCommandInternal 0x002E9BE0u
#define SEAM_BinaryStream_writeBlockPos 0x007DA49Cu
#define SEAM_BinaryStream_writeEntityUniqueId 0x007D9AA8u
#define SEAM_BinaryStream_writeFloat 0x001BC460u
#define SEAM_BinaryStream_writeFloatValue 0x001BC214u
#define SEAM_BinaryStream_writeStringStorage 0x001BC8B4u
#define SEAM_BinaryStream_writeUnsignedInt 0x001BC5E8u
#define SEAM_BinaryStream_writeUnsignedInt64 0x001BC584u
#define SEAM_BinaryStream_writeUuid 0x007DA920u
#define SEAM_BlockCommandOrigin_getWorldPosition 0x006F49C0u
#define SEAM_BlockCommandOrigin_vtable 0x009B9380u
#define SEAM_BlockSource_fireAreaChanged 0x00176658u
#define SEAM_Block_DEPRECATEDcallOnGraphicsModeChanged 0x005BD9B0u
#define SEAM_Bootstrap_payloadBase 0x0045F000u
#define SEAM_ClientInput_menuControllerAxis 0x003E870Cu
#define SEAM_ClientInstance_getTextures 0x006C1120u
#define SEAM_ClientNetworkHandler_addEntity_classificationHook 0x0048CA00u
#define SEAM_ClientNetworkHandler_addEntity_classificationResume 0x0048CA08
#define SEAM_ClientNetworkHandler_addEntity_legacyClassificationHook 0x0048CA3Cu
#define SEAM_ClientNetworkHandler_addEntity_legacyClassificationResume 0x0048CA44
#define SEAM_ClientNetworkHandler_addEntity_spawnHook 0x0048CBA0u
#define SEAM_ClientNetworkHandler_addEntity_spawnResume 0x0048CBA8
#define SEAM_ClientNetworkHandler_handleChunkRadiusUpdatedPacket 0x00600640u
#define SEAM_Player_setChunkRadius 0x00600660u
#define SEAM_Level_findFirstPlayer 0x007212A8u
#define SEAM_ClientNetworkHandler_handleContainerOpenPacket 0x0048ED2Cu
#define SEAM_ClientNetworkHandler_handleContainerSetContentPacket 0x0049056Cu
#define SEAM_ClientNetworkHandler_handleFullChunkMapPacket 0x0049A77Cu
#define SEAM_ClientNetworkHandler_handleMapInfoRequestPacket 0x003250C0u
#define SEAM_ClientNetworkHandler_handleMapItemDataPacketImpl 0x00325560u
#define SEAM_ClientNetworkHandler_handlePlayStatusPacket 0x003EB03Cu
#define SEAM_ClientNetworkHandler_handleResourcePackChunkDataPacket 0x003ECDC4u
#define SEAM_ClientNetworkHandler_handleResourcePackDataInfoPacketDefault 0x003ECDC0u
#define SEAM_ClientNetworkHandler_handleSetTitlePacket 0x003EAA5Cu
#define SEAM_ClientNetworkHandler_setConnectionStatus 0x0070D770u
#define SEAM_ClientNetworkHandler_startGame_creativeHook 0x0048D7E0u
#define SEAM_ClientNetworkHandler_startGame_creativeResume 0x0048D8C4
#define SEAM_CloudRenderer_distanceSquaredLiteral 0x003C539Cu
#define SEAM_CloudRenderer_heightLiteral 0x003C5394u
#define SEAM_CloudRenderer_heightOffsetLiteral 0x003C5398u
#define SEAM_CommandBlockComponent_init 0x00409DE8u
#define SEAM_CommandBlockEntity_getMode 0x006F4D08u
#define SEAM_CommandBlockEntity_isConditional 0x006F4B64u
#define SEAM_ContainerCreativeScreen_vtable 0x009C30BCu
#define SEAM_InventoryTab_pointerSelect 0x001CF814u
#define SEAM_CreativeInventory_pageNavigationButton 0x0045AE00u
#define SEAM_CreativeInventory_gridNavigationControl 0x0045AF70u
#define SEAM_CreativeInventory_gridNavigationResume 0x0045AF78u
#define SEAM_CreativeInventory_nextPageSelection 0x0045A474u
#define SEAM_CreativeInventory_previousPageSelection 0x0045C314u
#define SEAM_TradeScreen_vtable 0x0099ECC4u
#define SEAM_HopperScreen_vtable 0x009A0908u
#define SEAM_BrewingScreen_vtable 0x009A3778u
#define SEAM_NewAnvilScreen_vtable 0x009AB9DCu
#define SEAM_NewChestScreen_vtable 0x009ABCD8u
#define SEAM_NewChestScreen_handlePagedSlotNavigation 0x00278874u
#define SEAM_NewHorseScreen_vtable 0x009ABFBCu
#define SEAM_NewBeaconScreen_vtable 0x009B02B4u
#define SEAM_NewFurnaceScreen_vtable 0x009B42C8u
#define SEAM_NewEnchantingScreen_vtable 0x009BCAA0u
#define SEAM_DropperDispenserScreen_vtable 0x009C20E4u
#define SEAM_TradeScreen_completeTrade 0x001B5B94u
#define SEAM_UpdateTradePacket_read 0x00387B94u
#define SEAM_ClientNetworkHandler_handleUpdateTradePacket 0x003EBDF0u
#define SEAM_LocalPlayer_openTradeScreen 0x001942A4u
#define SEAM_TradeableComponent_completeTradeAtIndex 0x003A9978u
#define SEAM_BaseSurvivalScreen_addItemOrDrop 0x006FBEE8u
#define SEAM_BaseSurvivalScreen_dtor 0x003B2DCCu
#define SEAM_InventoryRenderer_renderDurability 0x001ED528u
#define SEAM_InventoryRenderer_renderCount 0x001ED0E4u
#define SEAM_ClientInstance_getScreen 0x00252474u
#define SEAM_Screen_setStickPosition 0x0061F62Cu
#define SEAM_Screen_setTouchPosition 0x0019C05Cu
#define SEAM_MenuGamePad_x 0x00AC0978u
#define SEAM_MenuGamePad_y 0x00AC0984u
#define SEAM_CraftingScreen_vtable 0x009A9068u
#define SEAM_TouchPad_physicalWidth 0x00919FCCu
#define SEAM_TouchPad_physicalHeight 0x00919FD0u
#define SEAM_ContainerScreen_onDirectionPressed 0x003B1A38u
#define SEAM_ContainerScreen_moveSelection 0x003AECECu
#define SEAM_ContainerController_renderInventoryActionTips 0x003AD490u
#define SEAM_Screen_dispatchTouchToActiveChildren 0x0061F284u
#define SEAM_Screen_onTouchRelease 0x0061F6F8u
#define SEAM_ContainerScreen_updateShared 0x003B24A8u
#define SEAM_ContainerScreen_healthLossCloseComparison 0x003AE5A0u
#define SEAM_ContainerScreen_transferCountCheck 0x003ADC44u
#define SEAM_ContainerScreen_transferCountResume 0x003ADC4Cu
#define SEAM_ContainerScreen_placeCountCheck 0x003AE15Cu
#define SEAM_ContainerScreen_placeCountResume 0x003AE164u
#define SEAM_ContainerScreen_placeDestroySource 0x003AE244u
#define SEAM_ContainerScreen_moveDestinationCheck 0x003B2070u
#define SEAM_ContainerScreen_moveDestinationResume 0x003B2078u
#define SEAM_ContainerInventoryScreen_vtable 0x009C0EF0u
#define SEAM_BaseSurvivalScreen_vtable 0x009BB53Cu
#define SEAM_ContainerScreen_render_shared 0x003B24F8u
#define SEAM_CraftingDataPacket_writeCraftingDataEntry 0x008CF5D0u
#define SEAM_DataItem_read 0x007E2FB0u
#define SEAM_DataItem_write 0x007DA634u
#define SEAM_DisplayContext_instance 0x00A35884u
#define SEAM_DisplayContext_submitFrame 0x004F87C4u
#define SEAM_DisplayContext_waitForDisplaySlot 0x004F8818u
#define SEAM_DisplayContext_displaySlotTest 0x004F8820u
#define SEAM_RenderDeviceCTR_onDisplayVblank 0x004F9044u       /* display. top display is 0x400 */
#define SEAM_RenderDeviceCTR_onCommandListComplete 0x004F9308u /* GX thread, also runs the vblank callback */
#define SEAM_RenderFrameAndDispatchClients 0x00230B28u
#define SEAM_QueueSdkDisplayBufferSwap 0x007C6CA4u /* nngxSwapBuffersByAddress(display, addr, addrB, width, format) */
#define SEAM_FrameTimerDisplay_render 0x0035CADCu  /* display, MinecraftGame */
#define SEAM_RenderDebugAndEndFrame_frameTimerGate 0x0023122Cu
#define SEAM_RenderDebugAndEndFrame_frameTimerCall 0x00231234u
#define SEAM_GameHeap_getArenaFreeAndUsedBytes 0x001399A8u /* free/used out pairs: main, graphics, streaming */
#define SEAM_Tessellator_drawImmediate 0x001B1904u         /* tessellator, material */
#define SEAM_UiGuiMaterial 0x00ABFC98u
#define SEAM_DropdownButton_buildChoices 0x005D94D4u
#define SEAM_DropdownButton_closeAndNotify 0x005D9948u
#define SEAM_DropdownButton_ctor 0x005D9BACu
#define SEAM_DropdownButton_moveSelection 0x005D91A0u
#define SEAM_DropdownButton_handleMappedButton 0x005D92FCu
#define SEAM_DropdownButton_renderExpanded 0x005D99B0u
#define SEAM_DropdownButton_setSelectedIndex 0x005D90B4u
#define SEAM_DropdownButton_vtable 0x009DA5B8u
#define SEAM_EntityCommandOrigin_ctor 0x00491C44u
#define SEAM_EntityCommandOrigin_dtor 0x00491C98u
#define SEAM_Entity_getInteraction 0x005EB198u
#define SEAM_Entity_removeFromLevel 0x005F6828u
#define SEAM_Font_draw 0x0055DA20u
#define SEAM_Font_buildRenderText 0x0055C320u
#define SEAM_Font_addGlyphCall 0x0055C618u
#define SEAM_Font_addBoldGlyphCall 0x0055C658u
#define SEAM_Font_glyphVertexCall0 0x0055CB2Cu
#define SEAM_Font_glyphVertexCall1 0x0055CB88u
#define SEAM_Font_glyphVertexCall2 0x0055CBD4u
#define SEAM_Font_glyphVertexCall3 0x0055CC10u
#define SEAM_Font_addGlyphQuad 0x0071A630u
#define SEAM_Font_ctor 0x0055ED60u
#define SEAM_Font_dtor 0x0055F354u
#define SEAM_Font_loadGlyphMetadata 0x0055E504u
#define SEAM_Font_getLineHeight 0x0055BE10u
#define SEAM_HudText_setClipCall 0x0033ED18u
#define SEAM_RenderMaterial_pushScissorOverride 0x004FC90Cu
#define SEAM_FrustumData_cubeInFrustum 0x0018F4F8u
#define SEAM_FullChunkDataPacket_vtable 0x009BC290u
#define SEAM_GameRulesChangedPacket_vtable 0x009C247Cu
#define SEAM_GameRulesChangedPacket_write 0x007DA4E4u
#define SEAM_GameRules_packRulesForNetwork 0x0073D110u
#define SEAM_GuiElement_drawOutline 0x001524D8u
#define SEAM_GuiText_vtable 0x009C98D8u
#define SEAM_IconButton_ctor 0x005D6B58u
#define SEAM_IconButton_setTexture 0x005D6A50u
#define SEAM_InGamePlayScreen_mapTexturePrefix 0x00677684u
#define SEAM_InGamePlayScreen_openCommandBlock 0x0019678Cu
#define SEAM_InGamePlayScreen_renderBottomScreen 0x006762BCu
#define SEAM_InGamePlayScreen_groundColor 0x00B16C38u
#define SEAM_InGamePlayScreen_updateMapData 0x00675488u
#define SEAM_InGamePlayScreen_renderHeldMaps 0x00677D3Cu
#define SEAM_HudScreen_destructor 0x00679340u
#define SEAM_InGamePlayScreen_uploadMapTexture 0x00677574u
#define SEAM_InGamePlayScreen_createSectorSprites \
    0x00675E5Cu /* rebuilds the 32 "map/<name>" sector textures and sprites at +0xD8 */
#define SEAM_ItemFrameRenderer_drawFrame 0x0036127Cu
#define SEAM_ItemFrameRenderer_drawItem 0x00360AD4u
#define SEAM_ItemFrameRenderer_mapShaderVectorLiteral 0x003615D8u
#define SEAM_ItemRenderer_renderGuiItem 0x006B734Cu
#define SEAM_JoinScreen_readinessResume 0x002692C8
#define SEAM_JoinScreen_update 0x00269F70u
#define SEAM_LevelChunk_deserializeBiomeDirtyFlags 0x0015A6F8u
#define SEAM_LevelChunk_deserializeBlockEntities 0x0015A750u
#define SEAM_LevelChunk_deserializeBlockExtraData 0x0015AD5Cu
#define SEAM_LevelChunk_deserializeBlockIds 0x00250FECu
#define SEAM_LevelChunk_deserializeHeightmapAndBiomes 0x00158204u
#define SEAM_LevelChunk_getHeightmap 0x00695BB4u
#define SEAM_LevelChunk_getTopRainBlockPos 0x0015968Cu
#define SEAM_LevelChunk_serializeBiomeDirtyFlags 0x00695FB4u
#define SEAM_LevelChunk_serializeBlockEntities 0x006961D4u
#define SEAM_LevelChunk_serializeBlockExtraData 0x006963D0u
#define SEAM_LevelChunk_serializeHeightmapAndBiomes 0x00695D48u
#define SEAM_LevelChunk_setBlockData_changedResume 0x00157D40
#define SEAM_LevelChunk_setBlockData_unchangedResume 0x00157D74
#define SEAM_LevelSettings_write 0x007D95F4u
#define SEAM_Level_getPrimaryLocalPlayer 0x00721370u
#define SEAM_Level_handleMapInfoRequest 0x005C80CCu
#define SEAM_LocalWirelessNetwork_createNetwork 0x00247030u
#define SEAM_LocalWirelessNetwork_finalizeByState 0x00107A94u
#define SEAM_LocalWirelessNetwork_getScanGeneration 0x0034A018u
#define SEAM_LocalWirelessNetwork_initialize 0x00246DF8u
#define SEAM_LocalWirelessNetwork_startScanRefresh 0x0034A048u
#define SEAM_LocalWirelessServerLocator_announceServer 0x0034A2B0u
#define SEAM_LocalWirelessServerLocator_stopAnnouncingServer 0x00246FD8u
#define SEAM_LoginPacket_read 0x0019A358u
#define SEAM_MapDecoration_constructor 0x002257B4u
#define SEAM_MapInfoRequestPacket_write 0x00702F44u
#define SEAM_MapItemDataPacket_read_extraIntsHook 0x004999ECu
#define SEAM_MapItemDataPacket_read_skipExtraIntsResume 0x00499A04
#define SEAM_MapItemDataPacket_write_extraIntsHook 0x00710320u
#define SEAM_MapItemDataPacket_write_skipExtraIntsResume 0x00710338
#define SEAM_MapItemSavedData_playerDecorationHook 0x003265B0u
#define SEAM_MapItemSavedData_playerDecorationResume 0x003265B8
#define SEAM_MapItemSavedData_setDirty 0x00327858u
#define SEAM_MapItemSavedData_updateTrackedDecorations 0x003244B8u
#define SEAM_MapItemSavedData_addDecoration 0x003248E8u
/* tickCarriedBy's Level::forEachPlayer callback, kept as a std::function invoker in the literal pool */
#define SEAM_MapItemSavedData_trackPlayerInvokerLiteral 0x0032488Cu
#define SEAM_MapItemSavedData_trackPlayerInvoker 0x008CCBECu
/* the tracked-marker update drops a marker whose entity this fetch can't find */
#define SEAM_MapItemSavedData_trackedEntityFetchCall 0x003263B4u
#define SEAM_MapItem_defaultBounds 0x00B2E560
#define SEAM_MapItem_updateMapData 0x0072C384u
#define SEAM_MapItem_updateMapData_getChunkCall 0x0072C8A4u
#define SEAM_MapItem_updateMapData_playerXDivideCall 0x0072C438u
#define SEAM_MapItem_updateMapData_playerZDivideCall 0x0072C488u
#define SEAM_MapItem_updateMapData_radiusDivideCall 0x0072C49Cu
#define SEAM_MapItem_updateMapData_centerXDivideCall 0x0072C7E4u
#define SEAM_MapItem_updateMapData_centerZDivideCall 0x0072C808u
#define SEAM_MapItem_updateMapData_heightDivideCall 0x0072CEE8u
#define SEAM_MapItem_updateMapData_depthDivideCall 0x0072CFF0u
#define SEAM_MapItem_updateMapData_boundsHook 0x0072C6B0u
#define SEAM_MapItem_updateMapData_boundsResume 0x0072C6B8
#define SEAM_MapItem_updateMapData_chunkHook 0x0072C8A8u
#define SEAM_MapItem_updateMapData_chunkResume 0x0072C8B0
#define SEAM_MapItem_updateMapData_elevationHook 0x0072CFF8u
#define SEAM_MapItem_updateMapData_elevationResume 0x0072D000
#define SEAM_MapItem_updateMapData_heightHook 0x0072CB48u
#define SEAM_MapItem_updateMapData_heightResume 0x0072CB50
#define SEAM_MapItem_updateMapData_nextRow 0x0072D3E4
#define SEAM_MapItem_updateMapData_rowHook 0x0072D144u
#define SEAM_MapItem_updateMapData_rowResume 0x0072D14C
#define SEAM_MapItem_updateMapData_startRowHook 0x0072C764u
#define SEAM_MapItem_updateMapData_startRowResume 0x0072C770
#define SEAM_MapRenderer_generateMeshes 0x0019A9E8u
#define SEAM_MapRenderer_setupShaderParameters 0x003BB7ACu
#define SEAM_MaterialPtr_ctor 0x004F149Cu
#define SEAM_Math_spheresIntersect 0x007374C4u
#define SEAM_MatrixStack_pop 0x0019B5C4u
#define SEAM_MatrixStack_push 0x0019B9DCu
#define SEAM_MatrixStack_top 0x0019B7A8u
#define SEAM_MatrixStack_world 0x00A358B8u
#define SEAM_Matrix_assign 0x005FC6A8u
#define SEAM_Matrix_copy4x4 0x0011E5CCu
#define SEAM_Matrix_multiply4x4 0x00725884u
#define SEAM_Matrix_copyCtor 0x005FC750u
#define SEAM_Matrix_multiply 0x005FBD7Cu
#define SEAM_Matrix_rotateAxis 0x0011E650u
#define SEAM_Matrix_scale 0x005FC1F8u
#define SEAM_Matrix_scaleVec3 0x005FC100u
#define SEAM_Matrix_translate 0x005FC40Cu
#define SEAM_Matrix_transposeInPlace 0x005FC56Cu
#define SEAM_Mesh_isReadyToRender 0x00718070u
#define SEAM_MinecartItem_useOn 0x006B393Cu
#define SEAM_EntityFactory_initialize 0x00212E80u
#define SEAM_EntityType_registry 0x00B0ACD4u
#define SEAM_EntityTypeRegistry_insertNode \
    0x007EDE64u /* ordered-tree insert. out node*, registry, flags, parent, record[4] */
#define SEAM_Minecart_normalTick 0x00659750u
#define SEAM_MinecraftGame_reloadClientResources 0x0022CCA8u
#define SEAM_MinecraftGame_reloadResourceTextures 0x0022CEB0u
#define SEAM_MinecraftGame_requestCommandExecution 0x006ECC94u
#define SEAM_MinecraftGame_resourceLoaderHook 0x002307A4u
#define SEAM_MultiplayerChoiceScreen_renderContentHook 0x004678B4u
#define SEAM_MultiplayerChoiceScreen_update 0x00467F7Cu
#define SEAM_MultiplayerService_setPeer 0x00623328u
#define SEAM_NetworkChunkSource_getIncomingChunk 0x003A2C6Cu
#define SEAM_NetworkHandler_processUploadQueues 0x004D0850u
#define SEAM_NetworkHandler_receivePacket 0x003EFFE0u
#define SEAM_NetworkHandler_update 0x00273AACu
#define SEAM_NetworkIdentifier_equalsTypeData 0x006EFAA0u
#define SEAM_NinePatchFactory_createSymmetrical 0x00338130u
#define SEAM_NinePatchFactory_ctor 0x003382F8u
#define SEAM_PlaySoundPacket_vtable 0x009B0AD8u
#define SEAM_PlayerListPacket_write 0x006E1BC0u
#define SEAM_Player_canInstantBuild 0x00727604u
#define SEAM_Player_getSectorArray 0x00606924u
#define SEAM_Player_getSelectedItemId 0x00726D50u
#define SEAM_Player_interact 0x00606CC0u
#define SEAM_Process_codeBytes 0x0093A000u
#define SEAM_Process_textRoundedBytes 0x00819000u
#define SEAM_RakNetInstance_host 0x00287B58u
#define SEAM_RakPeer_SetMaximumIncomingConnections 0x0061A634u
#define SEAM_RakNetInstance_startup 0x0023A79Cu
#define SEAM_RakNetSocket2_3DS_receiveResult 0x0061C7A4u
#define SEAM_RakNetSocket2_3DS_receiveThread 0x0061C650u
#define SEAM_RakPeer_shutdown 0x0061BA38u
#define SEAM_RakPeer_startup 0x0061B2C0u
#define SEAM_RasterizerState3DS_bind 0x00715DD8u
#define SEAM_RasterizerState3DS_convertScissor 0x004FD8B8u
#define SEAM_ReadOnlyBinaryStream_getByte 0x003F9DB8u
#define SEAM_ReadOnlyBinaryStream_getSignedBigEndianInt 0x003F9C4Cu
#define SEAM_ReadOnlyBinaryStream_getStringStorage 0x003FA144u
#define SEAM_ResourcePackChunkDataPacket_handle 0x0070FEC0u
#define SEAM_ResourcePackDataInfoPacket_handle 0x0070F740u
#define SEAM_ResourcePacksInfoPacket_read_resourceIdCall 0x0046AF84u
#define SEAM_ResourcePacksInfoPacket_read_resourceVersionCall 0x0046AF90u
#define SEAM_ResourcePacksInfoPacket_read_resourceSizeCall 0x0046AF9Cu
#define SEAM_ResourcePacksInfoPacket_read_behaviorIdCall 0x0046B0C4u
#define SEAM_ResourcePacksInfoPacket_read_behaviorVersionCall 0x0046B0D0u
#define SEAM_ResourcePacksInfoPacket_read_behaviorSizeCall 0x0046B0DCu
#define SEAM_PlayerListPacket_readSkinCall 0x0033AD10u
#define SEAM_ResourcePacksInfoPacket_read 0x0046AF10u
#define SEAM_ResourcePacksInfoPacket_write 0x0070B46Cu
#define SEAM_Screen_handleButtonRelease 0x0061FD30u
#define SEAM_Screen_init 0x00620D24u
#define SEAM_Screen_onKeyRepeat 0x00620A24u
#define SEAM_Screen_renderDirtBackground 0x00620794u
#define SEAM_Screen_buildDirtBackground 0x0061FE40u
#define SEAM_Screen_renderBackground 0x00620744u
#define SEAM_Screen_topDimensions 0x00919FC4u
#define SEAM_ScrollGuiElementContainer_childOutlineReturn 0x0042BD94u
#define SEAM_ScrollGuiElementContainer_render 0x0042BB78u
#define SEAM_ScrollGuiElementsScreen_setSelected 0x003DCA74u
#define SEAM_SelectorRegistry_map 0x00AC6C6Cu
#define SEAM_ServerChunkSender_sendChunkData 0x001E687Cu
#define SEAM_ServerNetworkHandler_disconnectClient 0x003FD368u
#define SEAM_ServerNetworkHandler_disconnectClientWithReason 0x003FD048u
#define SEAM_ServerNetworkHandler_handleLoginPacket 0x003FD5CCu
#define SEAM_ClientNetworkHandler_handleLevelSoundEventPacket 0x003EC74Cu
#define SEAM_ServerNetworkHandler_handleLevelSoundEventPacket 0x00401D64u
#define SEAM_Entity_playSound 0x005F8278u
#define SEAM_ServerNetworkHandler_handleMapInfoRequestPacket 0x00401AE8u
#define SEAM_ServerPlayer_tickWorld 0x001E8D40u
#define SEAM_ServerPlayer_baseWorldTickCall 0x001E8D4Cu
#define SEAM_ServerPlayer_sendQueuedChunksCall 0x001E8D58u
#define SEAM_ServerPlayer_entitySyncCall 0x001E8D60u
#define SEAM_ServerPlayer_sendQueuedChunks 0x001E70D8u
#define SEAM_ServerPlayer_entitySync 0x001E7AB0u
#define SEAM_ServerPlayer_scanForNewEntities_captureHook 0x001E765Cu
#define SEAM_ServerPlayer_scanForNewEntities_captureResume 0x001E76C0u
#define SEAM_ServerPlayer_scanForNewEntities_playerCallback 0x008CC8D8u
#define SEAM_ServiceLocator_getInstance 0x00444CA0u
#define SEAM_ServiceLocator_getService 0x00444CB0u
#define SEAM_SetDifficultyPacket_vtable 0x009BD390u
#define SEAM_SignBlockEntity_setMessage 0x002DAAE8u
#define SEAM_SignRenderer_firstLineCopy 0x001EA2D0u
#define SEAM_SignRenderer_secondLineCopy 0x001EA328u
#define SEAM_SignRenderer_glyphScale 0x001EA3B0u
#define SEAM_SignRenderer_glyphScaleResume 0x001EA3B8u
#define SEAM_SkinInfo_getSkinModel 0x001EBE68u
#define SEAM_SkinInfo_setSkinId 0x001EBAE0u
#define SEAM_SkinPickerRow_selectChild 0x001EB3C0u
#define SEAM_SkinRenderer_render 0x001EC148u
#define SEAM_SkinRepository_getName 0x0072D964u
#define SEAM_SkinRepository_getSkinId 0x006D0240u
#define SEAM_SkinRepository_readyHook 0x002B2BD8u
#define SEAM_SkinRepository_initialSelectionSave 0x002B28B4u
#define SEAM_SkinRepository_initialSelectionSaveResume 0x002B28E4u
#define SEAM_SplashLoader_payloadBase 0x0045DAF0u
#define SEAM_StringKeyedRegistry_getOrInsert 0x008DFAA4u
#define SEAM_SubChunk_reset 0x006618DCu
#define SEAM_Tessellator_colorABGR 0x001B30A8u
#define SEAM_Tessellator_colorRGBAFloats 0x001B1FECu
#define SEAM_Tessellator_tex 0x001B17B8u
#define SEAM_Tessellator_vertex 0x001B2444
#define SEAM_Tessellator_writeColorAndPackedUVs 0x001B0F68u
#define SEAM_Tessellator_writeFallbackFormat 0x001B0DFCu
#define SEAM_TextEditScreen_dtor 0x002B90DCu
#define SEAM_TextInputControl_beginEdit 0x00646188u
#define SEAM_NewAnvilScreen_vtable 0x009AB9DCu
#define SEAM_TextEditScreen_getCaretPosition 0x002B7444u
#define SEAM_TextEditScreen_render 0x002B86E0u
#define SEAM_TextEditScreen_render_lineHeightCall 0x002B8CE8u
#define SEAM_TextEditScreen_render_selectedLineDrawCall 0x002B8EB4u
#define SEAM_TextEditScreen_render_selectedLineHeightCall 0x002B8DA4u
#define SEAM_TextEditScreen_setupScreen 0x002B7808u
#define SEAM_TextEditScreen_tick 0x002B827Cu
#define SEAM_TextureGroup_createEmptyTexture 0x004F4038u
#define SEAM_TextureGroup_getTexture 0x004F3F88u
#define SEAM_TexturePtr_ctorResource 0x004F06F4u
#define SEAM_TexturePtr_get 0x00714860u
#define SEAM_Vec3Option_ctorFirst 0x0038AC04u
#define SEAM_Vec4_add 0x00125360u
#define SEAM_Vec4_scale 0x0012533Cu
#define SEAM_WorldSelectionTabScreen_render 0x005D7020u
#define SEAM_WorldSelectionTabScreen_vtable_candidate 0x009B8680u
#define SEAM_WorldSettingsScreen_handleMappedButton 0x003DCBCCu
#define SEAM_gstd_atan2f 0x0074ED84u
#define SEAM_gstd_ceilf_copy_0074f1b0 0x0074F1B0u
#define SEAM_gstd_fmodf 0x0074F334u
#define SEAM_gstd_roundf 0x0074FD78u
#define SEAM_gstd_string_concat 0x00917B28u
#define SEAM_gstd_truncf 0x0074F240u
#define SEAM_gsvc_Break 0x00125BC0u
#define SEAM_gsvc_CreateThread 0x0010F20Cu
#define SEAM_nn_os_Thread_ThreadStart \
    0x001215CCu /* SDK FunctionInfo invoke/destroy, TLS setup/destruction, ExitThread */
#define SEAM_nn_os_LightEvent_Initialize 0x00122F28u
#define SEAM_nn_os_LightEvent_Wait 0x00122F5Cu
#define SEAM_nn_os_LightEvent_Signal 0x001299F0u
#define SEAM_nn_ac_connectWithConfigAsync 0x004A9004u
#define SEAM_nn_ac_CreateDefaultConfig 0x004A8FB0u
#define SEAM_nn_ac_Finalize 0x004A9408u
#define SEAM_nn_ac_GetConnectResult 0x004A8F70u
#define SEAM_nn_ac_Initialize 0x004A8DA8u
#define SEAM_nn_ac_IsConnected 0x004A8EC0u
#define SEAM_nn_gd_FogStage_UploadFogLookUpTableFloat 0x004B5CF4u
#define SEAM_nn_gd_RasterizerStage_EnableScissor 0x004B2688u
#define SEAM_nn_gd_RasterizerStage_SetScissor 0x004B2364u
#define SEAM_nn_gxlow_FlushDataCache 0x004C806Cu
#define SEAM_nn_gxlow_SetBufferSwap 0x004C7F64u
#define SEAM_nn_hid_ExtraPadReader_ReadLatest 0x0011298Cu
#define SEAM_nn_hid_SharedMemory 0x00B2A604u
#define SEAM_nn_uds_Attach 0x004C6AACu
#define SEAM_nn_uds_ConnectNetwork 0x004C604Cu
#define SEAM_nn_uds_CreateEndpoint 0x004C6140u
#define SEAM_nn_uds_CreateNetwork 0x004C5ED4u
#define SEAM_nn_uds_DestroyEndpoint 0x0011C380u
#define SEAM_nn_uds_DestroyNetwork 0x0010BF60u
#define SEAM_nn_uds_DestroyNetworkAlternate 0x0011313Cu
#define SEAM_nn_uds_Finalize 0x0010BFD0u
#define SEAM_nn_uds_GetConnectionStatus 0x004C63F0u
#define SEAM_nn_uds_Initialize 0x004C5C10u
#define SEAM_nn_uds_ReceiveFrom 0x004C5CE0u
#define SEAM_nn_uds_Scan 0x004C68E4u
#define SEAM_nn_uds_ScanResultReader_GetFirstDescription 0x004C6280u
#define SEAM_nn_uds_ScanResultReader_GetNextDescription 0x004C6224u
#define SEAM_nn_uds_SendTo 0x004C6C08u
#define SEAM_nn_uds_SetApplicationDataToBeacon 0x004C65D0u
#define SEAM_nngxWaitCmdlistDone 0x007C6DA8u
#define SEAM_nngxSetTimeout 0x007C698Cu
#define SEAM_nngxCommandQueue_state 0x00B17308u
#define SEAM_GspGpu_state 0x00A35ED0u
#define SEAM_utf8_decode_char 0x0011E394u

/* Expand a seam as a literal inside inline assembly without a second address table */
#define NUMC3DS_SEAM_ASM_LITERAL(value) #value
#define NUMC3DS_SEAM_ASM(value) NUMC3DS_SEAM_ASM_LITERAL(value)

#define SEAM_Process_imageBase 0x00100000u
#define SEAM_Entity_copyName 0x00724730u

#define SEAM_AchievementManager_registerLeaderCall 0x0042C76Cu
#define SEAM_AchievementManager_registryCountAssert 0x0042D688u
#define SEAM_AchievementManager_registryReserveCount 0x0042C560u
#define SEAM_LevelChunkStorage_invalidRecordPanic 0x001F53E0u
#define SEAM_LevelChunk_setBlockData_writeHook 0x00157D3Cu
#define SEAM_MinecraftGame_newOrLoad_maxWorldGuard 0x002D3E58u
#define SEAM_InGamePlayScreen_pick_emptyEntitiesBranch 0x0031F314u
#define SEAM_InGamePlayScreen_pick_zeroInitialization 0x0031F318u
#define SEAM_InGamePlayScreen_pick_candidateCheck 0x0031F794u
#define SEAM_InGamePlayScreen_pick_candidateBranch 0x0031F798u
#define SEAM_InGamePlayScreen_pick_entityRangeFlagLoad 0x0031F79Cu
#define SEAM_InGamePlayScreen_pick_missKindInitialization 0x0031F7A0u
#define SEAM_InGamePlayScreen_pick_rejectedEntityLevelLoad 0x0031F7FCu
#define SEAM_InGamePlayScreen_pick_rejectedEntityHitAddress 0x0031F800u
#define SEAM_InGamePlayScreen_pick_rejectedEntityClear 0x0031F804u
#define SEAM_InGamePlayScreen_pick_occludedEntityBranch 0x0031F82Cu
#define SEAM_InGamePlayScreen_pick_entitySearchEnd 0x0031F790u
#define SEAM_InGamePlayScreen_pick_reachAround 0x0031F864u
#define SEAM_InGamePlayScreen_pick_validateDistance 0x0031F994u
#define SEAM_BaseEntityRenderer_nameTagAlphaLiteral 0x0079C02Cu
#define SEAM_LevelRendererPlayer_destroyProgress_timeCast 0x003CE810u
#define SEAM_GameMode_destroyProgress_elapsedSubtract 0x0065051Cu
#define SEAM_GameMode_destroyProgress_deltaCast 0x00650524u
#define SEAM_GameMode_destroyProgress_floatSubtract 0x00650534u
#define SEAM_LevelRendererPlayer_destroyProgress_elapsedSubtract 0x003CE818u
#define SEAM_LevelRendererPlayer_destroyProgress_deltaCast 0x003CE820u
#define SEAM_LevelRendererPlayer_destroyProgress_tickScaleLoad 0x003CE828u
#define SEAM_Patch_AllocUsedBlockFromFreeBlock_strgt_r1_r3_12 0x0011BD0Cu
#define SEAM_Patch_AllocUsedBlockFromFreeBlock_strgt_r3_r1_8 0x0011BD18u
#define SEAM_Patch_AllocUsedBlockFromFreeBlock_strle_r1_r0_0 0x0011BD10u
#define SEAM_Patch_AllocUsedBlockFromFreeBlock_strle_r3_r0_4 0x0011BD20u
#define SEAM_Patch_BaseInventoryScreen_isSlotEmpty_cmp_slot_4 0x006FBC30u
#define SEAM_Patch_BlockPos_ctorFloats_inst_0 0x0064AAB8u
#define SEAM_Patch_BlockPos_ctorFloats_inst_1 0x0064AABCu
#define SEAM_Patch_BlockPos_ctorFloats_inst_10 0x0064AAE0u
#define SEAM_Patch_BlockPos_ctorFloats_inst_11 0x0064AAE4u
#define SEAM_Patch_BlockPos_ctorFloats_inst_12 0x0064AAE8u
#define SEAM_Patch_BlockPos_ctorFloats_inst_13 0x0064AAECu
#define SEAM_Patch_BlockPos_ctorFloats_inst_14 0x0064AAF0u
#define SEAM_Patch_BlockPos_ctorFloats_inst_15 0x0064AAF4u
#define SEAM_Patch_BlockPos_ctorFloats_inst_16 0x0064AAF8u
#define SEAM_Patch_BlockPos_ctorFloats_inst_17 0x0064AAFCu
#define SEAM_Patch_BlockPos_ctorFloats_inst_18 0x0064AB00u
#define SEAM_Patch_BlockPos_ctorFloats_inst_2 0x0064AAC0u
#define SEAM_Patch_BlockPos_ctorFloats_inst_3 0x0064AAC4u
#define SEAM_Patch_BlockPos_ctorFloats_inst_4 0x0064AAC8u
#define SEAM_Patch_BlockPos_ctorFloats_inst_5 0x0064AACCu
#define SEAM_Patch_BlockPos_ctorFloats_inst_6 0x0064AAD0u
#define SEAM_Patch_BlockPos_ctorFloats_inst_7 0x0064AAD4u
#define SEAM_Patch_BlockPos_ctorFloats_inst_8 0x0064AAD8u
#define SEAM_Patch_BlockPos_ctorFloats_inst_9 0x0064AADCu
#define SEAM_Patch_BlockPos_ctorVec3_inst_0 0x0064A984u
#define SEAM_Patch_BlockPos_ctorVec3_inst_1 0x0064A988u
#define SEAM_Patch_BlockPos_ctorVec3_inst_10 0x0064A9ACu
#define SEAM_Patch_BlockPos_ctorVec3_inst_11 0x0064A9B0u
#define SEAM_Patch_BlockPos_ctorVec3_inst_12 0x0064A9B4u
#define SEAM_Patch_BlockPos_ctorVec3_inst_2 0x0064A98Cu
#define SEAM_Patch_BlockPos_ctorVec3_inst_3 0x0064A990u
#define SEAM_Patch_BlockPos_ctorVec3_inst_4 0x0064A994u
#define SEAM_Patch_BlockPos_ctorVec3_inst_5 0x0064A998u
#define SEAM_Patch_BlockPos_ctorVec3_inst_6 0x0064A99Cu
#define SEAM_Patch_BlockPos_ctorVec3_inst_7 0x0064A9A0u
#define SEAM_Patch_BlockPos_ctorVec3_inst_8 0x0064A9A4u
#define SEAM_Patch_BlockPos_ctorVec3_inst_9 0x0064A9A8u
#define SEAM_Patch_BlockSource_occludes_and_r0_r0_1 0x006BB098u
#define SEAM_Patch_BlockSource_occludes_bx_lr 0x006BB09Cu
#define SEAM_Patch_BlockSource_occludes_ldr_r0_r0 0x006BB090u
#define SEAM_Patch_BlockSource_occludes_lsr_r0_r0_r1 0x006BB094u
#define SEAM_Patch_ContainerInventoryScreen_canSwapOrPlace_cmp_slot_4 0x00706A20u
#define SEAM_Patch_ContainerInventoryScreen_getItem_cmp_slot_4 0x00706954u
#define SEAM_Patch_ContainerInventoryScreen_init_button_count_5 0x0042EDBCu
#define SEAM_Patch_ContainerInventoryScreen_init_button_start_X_77px 0x0042E988u
#define SEAM_Patch_ContainerInventoryScreen_isValidSlot_cmp_slot_4 0x00706ABCu
#define SEAM_Patch_ContainerInventoryScreen_renderCursor_cmp_slot_4 0x0042DF28u
#define SEAM_Patch_ContainerInventoryScreen_renderCursor_start_X_75px 0x0042DF14u
#define SEAM_Patch_ContainerInventoryScreen_renderHover_slot_count_5 0x0042DEDCu
#define SEAM_Patch_ContainerInventoryScreen_renderHover_slot_start_X_76px 0x0042DCF0u
#define SEAM_Patch_ContainerInventoryScreen_render_slot_background_5_boxes 0x0042E810u
#define SEAM_Patch_ContainerInventoryScreen_render_slot_background_start_X_76_0f 0x0042EE08u
#define SEAM_Patch_ContainerInventoryScreen_render_slot_count_5 0x0042EFECu
#define SEAM_Patch_ContainerInventoryScreen_render_slot_start_X_76px 0x0042EE60u
#define SEAM_Patch_ContainerInventoryScreen_touchClick_equip_navigation_1 0x0042E5FCu
#define SEAM_Patch_ContainerInventoryScreen_touchClick_equip_navigation_2 0x0042E6B0u
#define SEAM_Patch_ContainerInventoryScreen_touchClick_equipment_slot_check 0x0042E528u
#define SEAM_Patch_EditWorldDeleteButtonShadow 0x002C765Cu
#define SEAM_Patch_EditWorldPlayButtonShadow 0x002C74A8u
#define SEAM_Patch_ItemInHandRenderer_renderOffhandItem_allow_empty_map_in_main_hand 0x00399FACu
#define SEAM_Patch_ItemInHandRenderer_renderOffhandItem_allow_filled_map_in_main_hand 0x00399F78u
#define SEAM_Patch_Keep_slider_thumb_travel_within_the_bar 0x00621D78u
#define SEAM_Patch_MapDecorationPlayerType 0x00326344u
#define SEAM_Patch_MapItemCmpRow 0x0072D148u
#define SEAM_Patch_MapItemFullRow 0x0072C74Cu
#define SEAM_Patch_MapItemLoadY 0x0072D140u
#define SEAM_Patch_MapItemLoopBle 0x0072D3FCu
#define SEAM_Patch_MapItemSafeStep 0x0072C73Cu
#define SEAM_Patch_MapItemSkipIsValid 0x0072C724u
#define SEAM_Patch_MapItemSkipUnpopulatedChunk 0x0072CB70u
#define SEAM_Patch_MapItemUpdateElev 0x0072D130u
#define SEAM_Patch_MapUploaderAddUuid 0x006775C0u
#define SEAM_Patch_MapUploaderBranch 0x006775BCu
#define SEAM_Patch_MapUploaderNullCheck 0x006775B8u
#define SEAM_Patch_MapUploaderSetDst 0x006775C8u
#define SEAM_Patch_Map_HUD_uploader_advance_destination_by_512_bytes 0x00677668u
#define SEAM_Patch_Map_HUD_uploader_advance_source_by_512_bytes 0x0067766Cu
#define SEAM_Patch_Map_HUD_uploader_copy_128_pixels_per_row 0x0067763Cu
#define SEAM_Patch_MinimapSkipCenterCursor 0x006764E0u
#define SEAM_Patch_Native_slider_layout_height_22 0x00234DB0u
#define SEAM_Patch_OptionItemDefaultOffsetCode 0x006A8058u
#define SEAM_Patch_OptionsRowWrapperOffsetCode 0x0044E5C0u
#define SEAM_Patch_Player_consumeTotem_disable_inventory_search 0x005FF8F8u
#define SEAM_Patch_Player_getEquippedTotem_disable_inventory_search 0x006015E0u
#define SEAM_Patch_SignRenderer_text_cell_height_and_row_pitch_10 0x001EA650u
#define SEAM_Patch_Slider_background_top_offset_3 0x00621CE0u
#define SEAM_Patch_Slider_border_top_offset_3 0x00621D64u
#define SEAM_Patch_Slider_bumps_use_grayscale_native_fill 0x00621EA0u
#define SEAM_Patch_Slider_grayscale_blue_channel 0x001DD16Cu
#define SEAM_Patch_Slider_grayscale_color_pointer 0x001DD160u
#define SEAM_Patch_Slider_grayscale_reads_gray_channel 0x001DD164u
#define SEAM_Patch_Slider_grayscale_red_channel 0x001DD168u
#define SEAM_Patch_Slider_grayscale_tail_calls_native_fill 0x001DD170u
#define SEAM_Patch_Slider_progress_gray_0_5 0x00621EC8u
#define SEAM_Patch_Slider_progress_top_offset_3 0x00621D18u
#define SEAM_Patch_Slider_progress_uses_grayscale_native_fill 0x00621D44u
#define SEAM_Patch_Slider_thumb_atlas_X_0 0x006219F8u
#define SEAM_Patch_Slider_thumb_atlas_Y_0 0x006219FCu
#define SEAM_Patch_Slider_thumb_control_resource_word_0 0x00621A70u
#define SEAM_Patch_Slider_thumb_control_resource_word_1 0x00621A74u
#define SEAM_Patch_Slider_thumb_control_resource_word_2 0x00621A78u
#define SEAM_Patch_Slider_thumb_control_resource_word_3 0x00621A7Cu
#define SEAM_Patch_Slider_thumb_control_resource_word_4 0x00621A80u
#define SEAM_Patch_Slider_thumb_control_resource_word_5 0x00621A84u
#define SEAM_Patch_Slider_thumb_control_resource_word_6 0x00621A88u
#define SEAM_Patch_Slider_thumb_height_22 0x00621ED0u
#define SEAM_Patch_Slider_thumb_left_matches_control_left 0x00621DA8u
#define SEAM_Patch_Slider_thumb_source_UV_height_22 0x00621A00u
#define SEAM_Patch_Slider_thumb_source_UV_width_14 0x006219F4u
#define SEAM_Patch_Slider_thumb_top_matches_control_top 0x00621D84u
#define SEAM_Patch_Slider_thumb_width_14 0x00621ED4u
#define SEAM_Patch_Slider_track_bottom_offset_18 0x00621CCCu
#define SEAM_Patch_Slider_track_outline_thickness_1 0x00621D4Cu
#define SEAM_Patch_Stepped_slider_stops_match_thumb_centers 0x00621E68u
#define SEAM_Patch_Stepped_slider_stops_match_thumb_travel 0x00621E18u
#define SEAM_Patch_Switch_state_getter_compares_enabled_flag 0x001DD154u
#define SEAM_Patch_Switch_state_getter_normalizes_enabled_flag 0x001DD158u
#define SEAM_Patch_Switch_state_getter_reads_enabled_flag 0x001DD150u
#define SEAM_Patch_Switch_state_getter_returns 0x001DD15Cu
#define SEAM_Patch_Switch_virtual_renderer_uses_complete_state_sprites 0x009A14D0u
#define SEAM_Patch_Switch_virtual_state_getter 0x009A14D4u
#define SEAM_Patch_TextEditScreen_button_menu_down_cmp_line_4 0x002B7694u
#define SEAM_Patch_TextEditScreen_cursor_bypasses_software_keyboard_queries 0x002B8C64u
#define SEAM_Patch_TextEditScreen_leaves_caret_rendering_to_SignScreen 0x002B8C60u
#define SEAM_Patch_TextEditScreen_preview_selects_top_screen 0x002B873Cu
#define SEAM_Patch_TextEditScreen_setup_leaves_software_keyboard_closed 0x002B7AACu
#define SEAM_Patch_TextEditScreen_text_cell_height_and_row_pitch_10 0x002B9024u
#define SEAM_Patch_TextureTessellator_X_sweep_load_previous_RGBA_value 0x003A914Cu
#define SEAM_Patch_TextureTessellator_X_sweep_preserve_previous_RGBA_value 0x003A915Cu
#define SEAM_Patch_TextureTessellator_Z_sweep_load_previous_RGBA_value 0x003A9474u
#define SEAM_Patch_TextureTessellator_Z_sweep_preserve_previous_RGBA_value 0x003A9484u
#define SEAM_Patch_TextureTessellator_lighting_use_supplied_RGBA_pixel 0x003A95D0u
#define SEAM_Patch_early_native_bootstrap_before_SkinRepository_ctor 0x0022CF64u
#define SEAM_Process_dataBase 0x00A29000u
#define SEAM_Process_rodataBase 0x00919000u
#define SEAM_Process_textBytes 0x00818824u
#define SEAM_Process_textEnd 0x00918824u
#define SEAM_Wolf_onTame 0x00583F14u

#define SEAM_SwitchButton_render 0x001DD150u
#define SEAM_SwitchButton_getState 0x00190198u
#define SEAM_SwitchButton_renderFullSprite 0x001901B8u

#define SEAM_LayeredFs_unmountPatch 0x00111E10u

#define SEAM_ResourcePackFileUploadManager_uploadResourcePack 0x004A8710u
#define SEAM_FileUploadManager_uploadFile 0x00359E80u
#define SEAM_FileUploadManager_generateMultiPartHelper 0x0035A71Cu
#define SEAM_SystemFilePicker_pickFile 0x00349448u
#define SEAM_ServerNetworkHandler_handleResourcePackChunkRequestPacket 0x0035A1FCu
#define SEAM_ServerNetworkHandler_handleResourcePackClientResponsePacket 0x00402A24u
#define SEAM_HostPack_behaviorBuiltinGuard 0x00402B28u
#define SEAM_HostPack_behaviorBuiltinResume 0x00402B30u
#define SEAM_HostPack_resourceBuiltinGuard 0x00403224u
#define SEAM_HostPack_resourceBuiltinResume 0x0040322Cu
#define SEAM_FileUploadManager_destruct 0x0035B090u
#define SEAM_FileUploadManager_destructPending 0x0035B094u
#define SEAM_FileUploadManager_destructResume 0x0035B09Cu
#define SEAM_ServerNetworkHandler_getPackUploadManager 0x004CFBD4u
#define SEAM_PackUploadManager_lookupMapCopy 0x004D027Cu
#define SEAM_PackUploadManager_lookupMapResume 0x004D0290u
#define SEAM_PackUploadManager_existingMapCopy 0x004CFF28u
#define SEAM_PackUploadManager_existingMapResume 0x004CFF48u
#define SEAM_PackUploadManager_copyMap 0x008DBC30u

/* MC3DS 1.9.19 furnace allocation, persistence and native stack policy */
#define SEAM_BlockEntity_createBlockEntity 0x0038AC4Cu
#define SEAM_FurnaceBlockEntity_ctor 0x00397CF0u
#define SEAM_FurnaceBlockEntity_vtable 0x009B9950u
#define SEAM_FurnaceBlockEntity_load 0x003974E4u
#define SEAM_FurnaceBlockEntity_save 0x006F5968u
#define SEAM_FurnaceBlockEntity_canPushInItem 0x0074B6FCu
#define SEAM_FurnaceScreen_canPlaceItem 0x006E1AF8u
#define SEAM_BlockEntity_tick 0x00173734u
#define SEAM_FurnaceBlockEntity_registerChangeListener 0x00397164u
#define SEAM_CompoundTag_putInt 0x00181EA0u
#define SEAM_CompoundTag_equals 0x006A0EB4u
#define SEAM_CompoundTag_remove 0x001818C8u
#define SEAM_ItemInstance_setUserData 0x001D0980u

/* extended block adapter hook sites (MC3DS v9408) */
#define SEAM_LevelRenderer_levelEvent_soundLoad 0x003CA8B0u
#define SEAM_LevelRenderer_levelSoundEvent_soundLoad 0x0074A5C0u

#define SEAM_GameMode_destroyBlock 0x0064F830u

/* native block mesh submission (MC3DS v9408) */
#define SEAM_BlockTessellator_getLightColor 0x002ECA14u
#define SEAM_BrightnessPair_toUV 0x0014CFF0u
#define SEAM_Tessellator_tex1Vec2 0x001B1B7Cu
#define SEAM_Tessellator_colorColor 0x001B1F00u
#define SEAM_BlockGraphics_textureForFace 0x00485048u

/* Block-break event identity transport */
#define SEAM_Level_sendLevelEventPacket 0x005CC7CCu
#define SEAM_LevelEventPacket_write 0x006E1624u
#define SEAM_LevelRenderer_levelEvent 0x003C9FE8u
#define SEAM_ItemInstance_ctor 0x001D28F4u

#define SEAM_ItemInstance_hurtAndBreak 0x001D09C0u

#define SEAM_CompoundTag_getCompound 0x006A0A9Cu

#define SEAM_CompoundTag_containsType 0x006A1114u

#endif

#define SEAM_ItemInstance_toNbt 0x006B27B4u

#define SEAM_ItemInstance_fromNbtCtor 0x001D1B30u

#define SEAM_Tag_writeNamedTag 0x004EF5E4u

#define SEAM_StringByteOutput_vtable 0x009B5C5Cu

/* version 6 native CDB key and record-width adaptations */
#define SEAM_ChunkStorageIndex_recordStride1 0x007D5258u
#define SEAM_ChunkStorageIndex_recordStride2 0x007D5318u
#define SEAM_ChunkStorageIndex_recordStride3 0x007D5340u
#define SEAM_ChunkStorageIndex_recordStride4 0x007D5344u
#define SEAM_ChunkStorageIndex_recordStride5 0x007D5348u
#define SEAM_ChunkStorageIndex_recordStride6 0x007D5538u
#define SEAM_ChunkStorageIndex_recordStride7 0x007D56B4u
#define SEAM_ChunkStorageIndex_recordStride8 0x007D58C0u
#define SEAM_ChunkStorageIndex_recordStride9 0x007D5E20u
#define SEAM_ChunkStorageIndex_recordStride10 0x007D6908u
#define SEAM_ChunkStorageIndex_recordStride11 0x007D6928u
#define SEAM_ChunkStorageIndex_recordStride12 0x007D7354u
#define SEAM_ChunkStorageIndex_recordStride13 0x007D73E4u
#define SEAM_ChunkStorageIndex_recordStride14 0x007D744Cu
#define SEAM_ChunkStorageIndex_recordStride15 0x007D74E4u
#define SEAM_ChunkStorageIndex_recordStride16 0x007D7930u
#define SEAM_ChunkStorageIndex_recordStride17 0x007D7A4Cu
#define SEAM_ChunkStorageIndex_recordStride18 0x007D7B5Cu
#define SEAM_ChunkStorageIndex_recordStride19 0x007D804Cu
#define SEAM_ChunkStorageIndex_recordStride20 0x007D80E8u
#define SEAM_ChunkStorageIndex_recordStride21 0x008B58D0u
#define SEAM_ChunkStorageIndex_recordStride22 0x008B5DBCu
#define SEAM_ChunkStorageIndex_removeRecordBytes 0x007D530Cu
#define SEAM_ChunkStorageIndex_removeRecordTail 0x007D5350u
#define SEAM_ChunkStorageIndex_constructRecordBytes 0x007D7500u
#define SEAM_ChunkStorageIndex_serializedRecordBytes 0x007D8080u
#define SEAM_ChunkStorageIndex_initialCapacity 0x001BE9D8u
#define SEAM_ChunkStorageIndex_chunkHeaderBytes 0x001BEFB0u
#define SEAM_ChunkStorageIndex_readKeyLowRange 0x001BEDF4u
#define SEAM_ChunkStorageIndex_writeKeyLowRange 0x001BEFBCu

#define SEAM_ItemInHandRenderer_offhandPoseScaleCall 0x0039A0E0u
#define SEAM_PlayerRenderer_prepareOffhandPose 0x002842A4u
#define SEAM_ItemInHandRenderer_offhandDrawCall 0x0039A170u
#define SEAM_ItemInHandRenderer_renderCachedMesh 0x00399B10u

/* old 3DS performance: rodata padding between the last rodata byte and .data, the startup routine makes it RWX
   together with the rest of rodata, so it holds the performance stubs, their state and the startup tables */
#define SEAM_Process_rodataEnd 0x00A28464u
/* Luma3DS LayeredFS writes its "lf:/luma/titles/<id>/romfs" path (39 bytes) at the end of rodata: keep clear */
#define SEAM_Old3DS_caveBase 0x00A28500u
#define SEAM_Old3DS_caveEnd 0x00A29000u
#define SEAM_Old3DS_startupBase 0x00460000u

#define SEAM_Sdk_setAppCpuTimeLimit 0x0010C530u
#define SEAM_FmodPool_sizeLiteral 0x00105918u
#define SEAM_GstdString_equalsCString 0x00125B4Cu
#define SEAM_LevelChunk_populateMobsCall 0x0015B94Cu
#define SEAM_Spawner_populateMobs 0x006442D0u
#define SEAM_Spawner_tick_categoryCapCheck 0x00643A18u
#define SEAM_Spawner_tick_mobCapCheck 0x00643CD4u
#define SEAM_ChunkSource_margin1 0x006000ACu
#define SEAM_ChunkSource_margin2 0x006000D0u
#define SEAM_ChunkSource_margin3 0x0060068Cu
#define SEAM_ChunkOffsets_initializer 0x007BBD10u
#define SEAM_FlipbookTexture_tick_body 0x006D39DCu
#define SEAM_FlipbookTexture_tick_end 0x006D4134u
#define SEAM_FlipbookTexture_tick_frameLoad 0x006D3A48u

#define SEAM_EntityRenderDispatcher_distanceCall 0x00449000u
#define SEAM_EntityRenderDispatcher_clearCall 0x00449020u
#define SEAM_MobRenderer_renderArmor 0x003C1668u
#define SEAM_MobRenderer_renderArmor_slot1 0x0099EFF4u
#define SEAM_MobRenderer_renderArmor_slot2 0x009A8210u
#define SEAM_MobRenderer_renderArmor_slot3 0x009AC6E8u
#define SEAM_MobRenderer_renderArmor_slot4 0x009B5608u
#define SEAM_MobRenderer_renderArmor_slot5 0x009BC55Cu
#define SEAM_MobRenderer_renderArmor_slot6 0x009C2E58u
#define SEAM_MobRenderer_renderArmor_slot7 0x009C5184u
#define SEAM_PlayerModel_render_overlays 0x001A2E78u
#define SEAM_PlayerModel_render_overlaysResume 0x001A2E7Cu
#define SEAM_PlayerModel_render_overlaysEnd 0x001A2EF0u
#define SEAM_BlockEntityRenderDispatcher_distanceCall 0x00494FB0u
#define SEAM_BlockEntityRenderDispatcher_renderCall 0x00495024u
#define SEAM_BlockEntityRenderDispatcher_render 0x00494E70u
#define SEAM_BlockEntityRenderDispatcher_rangeSquared 0x00495038u
#define SEAM_SignRenderer_textCall 0x001EAC24u
#define SEAM_SignRenderer_renderText 0x001EA248u

#define SEAM_BottomScreenPass_prepareSlot 0x009C5D30u
#define SEAM_BottomScreenPass_renderSlot 0x009C5D34u
#define SEAM_BottomScreenPass_prepare 0x004CC53Cu
#define SEAM_BottomScreenPass_render 0x004CC4E4u
#define SEAM_BottomScreenPass_clearCall 0x004CC598u
#define SEAM_RenderTarget_clear 0x004FB1BCu
#define SEAM_HudScreen_tick_mapUpdateCall 0x00678F78u
#define SEAM_Level_tickEntity_call 0x008CD708u
#define SEAM_RemotePlayer_tickSlot 0x009A1BCCu
#define SEAM_RemotePlayer_tick 0x001E1784u
#define SEAM_Player_familyVfunc 0x00600D28u
#define SEAM_SoundBank_fileNamePointer 0x00A35A44u
#define SEAM_SoundBank_fileName 0x00A14B68u
#define SEAM_SdkHeap_allocate 0x00112530u /* (heap, size, alignment): negative alignment searches from the end */
#define SEAM_SdkHeap_free 0x00123B98u     /* (heap, payload) */
#define SEAM_HudScreen_tick 0x00678BD8u
#define SEAM_Mob_normalTick 0x004ED494u
#define SEAM_Entity_move 0x005F44A4u
