/*----------------------------------------------------------------------------
 ChuGL: Unified Audiovisual Programming in ChucK

 Copyright (c) 2023 Andrew Zhu Aday and Ge Wang. All rights reserved.
   http://chuck.stanford.edu/chugl/
   http://chuck.cs.princeton.edu/chugl/

 MIT License

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
-----------------------------------------------------------------------------*/

// clang-format off
#include "all.cpp"
#include "ulib_helper.h"

// ulibs
#include "ulib_color.cpp"
#include "ulib_box2d.cpp"
#include "ulib_component.cpp"
#include "ulib_camera.cpp"
#include "ulib_scene.cpp"
#include "ulib_geometry.cpp"
#include "ulib_imgui.cpp"
#include "ulib_material.cpp"
#include "ulib_texture.cpp"
#include "ulib_text.cpp"
#include "ulib_window.cpp"
#include "ulib_pass.cpp"
#include "ulib_buffer.cpp"
#include "ulib_light.cpp"

#include "ulib_video.cpp"
#include "ulib_assloader.cpp"

// vendor
#include <sokol/sokol_time.h>
#include <tinyfiledialogs/tinyfiledialogs.h>
#include <tinycthread/tinycthread.h>

// clang-format on

static f64 ckdt_sec      = 0;
static f64 system_dt_sec = 0;
static App chugl_app     = {};

t_CKBOOL chugl_main_loop_hook(void* bindle)
{
    UNUSED_VAR(bindle);

    ASSERT(g_chuglAPI && g_chuglVM);

    App::init(&chugl_app, g_chuglVM, g_chuglAPI);
    App::start(&chugl_app); // blocking

    { // cleanup (after exiting main loop)
        // remove all shreds (should trigger shutdown, unless running in --loop
        // mode)
        if (g_chuglVM && g_chuglAPI) g_chuglAPI->vm->remove_all_shreds(g_chuglVM);

        App::end(&chugl_app);
    }

    return true;
}

t_CKBOOL chugl_main_loop_quit(void* bindle)
{
    UNUSED_VAR(bindle);

    // TODO: release per-chugl instances
    // * ck-strings created inside g_builtin_ckobjs
    // * main camera

    // NOT freeing SG components here because causes race with audio/graphics thread
    // we let the OS free for us
    // SG_Free();

    return true;
}

// ChuGL chugin info func
CK_DLL_INFO(ChuGL)
{
    // set module name
    QUERY->setname(QUERY, "ChuGL");

    // set info
    QUERY->setinfo(QUERY, CHUGIN_INFO_AUTHORS, "Andrew Zhu Aday & Ge Wang");
    QUERY->setinfo(QUERY, CHUGIN_INFO_CHUGIN_VERSION, CHUGL_VERSION_STRING);
    QUERY->setinfo(
      QUERY, CHUGIN_INFO_DESCRIPTION,
      "ChuGL (ChucK Graphics Library) is a unified audiovisual programming "
      "framework built into the ChucK programming language.");
    QUERY->setinfo(QUERY, CHUGIN_INFO_URL, "https://chuck.stanford.edu/chugl/");
    QUERY->setinfo(QUERY, CHUGIN_INFO_EMAIL, "azaday@ccrma.stanford.edu");

    { // setup
        // initialize performance counters
        stm_setup();
    }
}

// ============================================================================
// Query
// ============================================================================

void processAsyncFileDialogResults(); // forward decl

static t_CKUINT chugl_next_frame_event_data_offset = 0;

// ChuGL_Stats fields
static t_CKUINT chugl_stats_xform_count_offset    = 0;
static t_CKUINT chugl_stats_scenes_count_offset   = 0;
static t_CKUINT chugl_stats_geo_count_offset      = 0;
static t_CKUINT chugl_stats_shader_count_offset   = 0;
static t_CKUINT chugl_stats_material_count_offset = 0;
static t_CKUINT chugl_stats_texture_count_offset  = 0;
static t_CKUINT chugl_stats_mesh_count_offset     = 0;
static t_CKUINT chugl_stats_camera_count_offset   = 0;
static t_CKUINT chugl_stats_pass_count_offset     = 0;
static t_CKUINT chugl_stats_buffer_count_offset   = 0;
static t_CKUINT chugl_stats_light_count_offset    = 0;
// no separate model field because its stored in SG_XformArena
// static t_CKUINT chugl_stats_model_count_offset    = 0;
static t_CKUINT chugl_stats_video_count_offset  = 0;
static t_CKUINT chugl_stats_webcam_count_offset = 0;

static t_CKUINT chugl_stats_xform_free_count_offset    = 0;
static t_CKUINT chugl_stats_scenes_free_count_offset   = 0;
static t_CKUINT chugl_stats_geo_free_count_offset      = 0;
static t_CKUINT chugl_stats_shader_free_count_offset   = 0;
static t_CKUINT chugl_stats_material_free_count_offset = 0;
static t_CKUINT chugl_stats_texture_free_count_offset  = 0;
static t_CKUINT chugl_stats_mesh_free_count_offset     = 0;
static t_CKUINT chugl_stats_camera_free_count_offset   = 0;
static t_CKUINT chugl_stats_pass_free_count_offset     = 0;
static t_CKUINT chugl_stats_buffer_free_count_offset   = 0;
static t_CKUINT chugl_stats_light_free_count_offset    = 0;
static t_CKUINT chugl_stats_video_free_count_offset    = 0;
static t_CKUINT chugl_stats_webcam_free_count_offset   = 0;

static void autoUpdateScenegraph(Arena* arena, SG_Scene* scene, Chuck_VM* VM,
                                 CK_DL_API API, t_CKINT _ggen_update_vt_offset)
{
    // only update once per frame
    if (scene->last_auto_update_frame == g_frame_count) return;

    // mark updated this frame
    scene->last_auto_update_frame = g_frame_count;

    Chuck_DL_Arg theArg;
    theArg.kind          = kindof_FLOAT;
    theArg.value.v_float = g_last_dt;

    u64 arena_orig_size              = arena->curr;
    *(ARENA_PUSH_TYPE(arena, SG_ID)) = scene->id;

    // BFS through graph
    // TODO: can just walk linearly through entity arenas instead?
    // but then how do we know if something is part of the active scene graph?
    while (arena->curr != arena_orig_size) {
        ARENA_POP_TYPE(arena, SG_ID);
        SG_ID sg_id = *(SG_ID*)Arena::top(arena);

        SG_Transform* xform = SG_GetTransform(sg_id);
        ASSERT(xform != NULL);

        Chuck_Object* ggen = xform->ckobj;
        ASSERT(ggen != NULL);

        Chuck_VM_Shred* origin_shred = chugin_getOriginShred(ggen);
        API->vm->invoke_mfun_immediate_mode(ggen, _ggen_update_vt_offset, VM,
                                            origin_shred, &theArg, 1);

        // get the xform from id again because invoking GGen.update() may
        // have created enough GGens to cause an array reallocation, invalidating
        // the xform pointer
        xform = SG_GetTransform(sg_id);

        // add children to stack
        if (xform) {
            size_t numChildren  = SG_Transform::numChildren(xform);
            SG_ID* children_ptr = ARENA_PUSH_COUNT(arena, SG_ID, numChildren);
            memcpy(children_ptr, xform->childrenIDs.base, sizeof(SG_ID) * numChildren);
        }
    }
}

static const char* BufferMapAsyncStatusToString(WGPUBufferMapAsyncStatus status)
{
    switch (status) {
        case WGPUBufferMapAsyncStatus_Success: {
            return "Success";
        } break;
        case WGPUBufferMapAsyncStatus_ValidationError: {
            return "Validation Error";
        } break;
        case WGPUBufferMapAsyncStatus_Unknown: {
            return "Unknown";
        } break;
        case WGPUBufferMapAsyncStatus_DeviceLost: {
            return "Device Lost";
        } break;
        case WGPUBufferMapAsyncStatus_DestroyedBeforeCallback: {
            return "Destroyed Before Callback";
        } break;
        case WGPUBufferMapAsyncStatus_UnmappedBeforeCallback: {
            return "Unmapped Before Callback";
        } break;
        case WGPUBufferMapAsyncStatus_MappingAlreadyPending: {
            return "Mapping Already Pending";
        } break;
        case WGPUBufferMapAsyncStatus_OffsetOutOfRange: {
            return "Offset Out Of Range";
        } break;
        case WGPUBufferMapAsyncStatus_SizeOutOfRange: {
            return "Size Out Of Range";
        } break;
        default: break;
    }
    ASSERT(false);
    return "Invalid Status";
}

static void FlushGraphicsToAudioCQ()
{
    CK_DL_API API = g_chuglAPI;
    // swap read/write queues
    CQ_SwapQueues(true);

    // flush command queue
    SG_Command* command = NULL;
    while (CQ_ReadCommandQueueIter(&command, true)) {
        switch (command->type) {
            case SG_COMMAND_G2A_TEXTURE_READ: {
                SG_Command_G2A_TextureRead* cmd = (SG_Command_G2A_TextureRead*)command;
                SG_Texture* texture             = SG_GetTexture(cmd->texture_id);
                defer(free(cmd->data_OWNED));

                // if texture was already GC'd, skip
                if (!texture) break;

                // check status
                if (cmd->status != WGPUBufferMapAsyncStatus_Success) {
                    log_warn("Texture[id=%d, name=%s] read failed with status: %s",
                             texture->id, texture->name,
                             BufferMapAsyncStatusToString(cmd->status));
                    break;
                }

                // else copy data to texture and broadcast event
                SG_Texture::updateTextureData(texture, cmd->data_OWNED,
                                              cmd->size_bytes);
            } break;
            case SG_COMMAND_G2A_FILES_DROPPED: {
                SG_Command_G2A_FilesDropped* cmd
                  = (SG_Command_G2A_FilesDropped*)command;
                char* paths = (char*)CQ_ReadCommandGetOffset(cmd->data_offset, true);
                int bytes_copied = 0;

                Chuck_ArrayInt* ck_string_arr = (Chuck_ArrayInt*)chugin_createCkObj(
                  g_chuck_types.string_array, true);
                for (int i = 0; i < cmd->count; i++) {
                    int n = strlen(paths) + 1;
                    g_chuglAPI->object->array_int_push_back(
                      ck_string_arr, (t_CKINT)chugin_createCkString(paths, false));
                    bytes_copied += n;
                    paths += n;
                }
                ASSERT(bytes_copied == cmd->size_bytes);

                if (g_dropped_files) {
                    g_chuglAPI->object->release((Chuck_Object*)g_dropped_files);
                }
                g_dropped_files = ck_string_arr;
            } break;
            case SG_COMMAND_G2A_TEXTURE_SAVE: {
                SG_Command_G2A_TextureSave* cmd = (SG_Command_G2A_TextureSave*)command;
                OBJ_MEMBER_INT((Chuck_Object*)cmd->texture_save_event,
                               texture_save_event_status_offset) = cmd->status;
                Event_Broadcast(cmd->texture_save_event);
                API->object->release((Chuck_Object*)cmd->texture_save_event);
            } break;
            case SG_COMMAND_G2A_GAMEPAD_STATE: {
                SG_Command_G2A_GamepadState* cmd
                  = (SG_Command_G2A_GamepadState*)command;
                CHUGL_Gamepad* gp = &CHUGL_Gamepads[cmd->gp_id];
                ASSERT(gp->connected);

                // axes state
                memcpy(gp->axes, cmd->state.axes, sizeof(gp->axes));

                // button state
                int num_buttons = ARRAY_LENGTH(cmd->state.buttons);
                for (int i = 0; i < num_buttons; ++i) {
                    u8 new_button  = cmd->state.buttons[i];
                    u8 prev_button = gp->buttons[i].down;

                    gp->buttons[i].pressed  = (new_button && !prev_button);
                    gp->buttons[i].released = (prev_button && !new_button);
                    gp->buttons[i].down     = new_button;
                }
            } break;
            case SG_COMMAND_G2A_GAMEPAD_CONNECT: {
                SG_Command_G2A_GamepadConnect* cmd
                  = (SG_Command_G2A_GamepadConnect*)command;
                CHUGL_Gamepad* gp = &CHUGL_Gamepads[cmd->gp_id];
                if (cmd->connected) {
                    gp->connected = 1;
                    snprintf(gp->name, sizeof(gp->name), "%s", cmd->name);
                } else {
                    memset(gp, 0, sizeof(*gp));
                }
            } break;
            default: ASSERT(false)
        }
    }

    CQ_ReadCommandQueueClear(true);
}

// MUST BE CALLED WITH waitingShredsLock LOCKED
static void chugl_GraphicsShredPerformNextFrameUpdate(Chuck_VM_Shred* SHRED)
{
    CK_DL_API API = g_chuglAPI;
    Chuck_VM* VM  = g_chuglVM;

    // see comment in chugl_next_frame
    bool allShredsWaiting = waitingShreds == registeredShreds.size();

    // when new shreds are sporked, they will have `allShredsWaiting = true`
    // so to prevent multiple updates, we also check against the last update frame
    // and only update if this is the first time this frame
    static i64 last_update_frame_count{ -1 };
    bool first_of_last_shreds_waited
      = last_update_frame_count != waiting_shreds_frame_count;
    if (allShredsWaiting) {
        last_update_frame_count = waiting_shreds_frame_count;
    }

    spinlock::unlock(&waitingShredsLock);

    // THIS IS A VERY IMPORTANT FUNCTION. See
    // https://trello.com/c/Gddnu21j/6-chuglrender-refactor-possible-deadlock-between-cglupdate-and-render
    // and
    // https://github.com/ccrma/chugl/blob/2023-chugl-int/design/multishred-render-1.ck
    // for further context

    // activate hook only on GG.nextFrame();
    if (!hookActivated) {
        hookActivated = true;
        hook->activate(hook);
    }

    if (allShredsWaiting && first_of_last_shreds_waited) {
        // if #waiting == #registered, all chugl shreds have finished work, and
        // we are safe to wakeup the renderer
        // TODO: bug. If a shred does NOT call GG.nextFrame in an infinite loop,
        // i.e. does nextFrame() once and then goes on to say process audio,
        // this code will stay be expecting that shred to call nextFrame() again
        // and waitingShreds will never == registeredShreds.size() thus hanging
        // the renderer

        { // process dt
            // process dt in audio samples
            static t_CKTIME chuglLastUpdateTime{ API->vm->now(VM) };

            t_CKTIME chuckTimeNow  = API->vm->now(VM);
            t_CKTIME chuckTimeDiff = chuckTimeNow - chuglLastUpdateTime;
            ckdt_sec               = chuckTimeDiff / API->vm->srate(VM);
            chuglLastUpdateTime    = chuckTimeNow;

            // process dt with OS-provided timer
            static u64 system_last_time{ stm_now() };
            u64 system_dt_ticks = stm_laptime(&system_last_time);
            system_dt_sec       = stm_sec(system_dt_ticks);

            // update render thread dt
            g_last_dt = CHUGL_Window_dt();
            g_frame_count++;

#ifdef CHUGL_DEBUG
            spinlock::lock(&waitingShredsLock);
            ASSERT(g_frame_count - 1 == waiting_shreds_frame_count);
            spinlock::unlock(&waitingShredsLock);
#endif
        }

        // traverse rendegraph chuck-defined update() on all render passes
        if (gg_config.auto_update_scenegraph) {
            SG_Pass* pass = SG_GetPass(gg_config.root_pass_id);
            while (pass) {
                if (pass->pass_type == SG_PassType_Scene) {
                    SG_Scene* scene = SG_GetScene(pass->scene_id);
                    if (scene) {
                        autoUpdateScenegraph(&audio_frame_arena, scene, g_chuglVM,
                                             g_chuglAPI, ggen_update_vt_offset);
                    }
                }
                pass = SG_GetPass(pass->next_pass_id);
            }
        }

        // signal the graphics-side that audio-side is done processing for
        // this frame
        Sync_SignalUpdateDone();

        // Garbage collect (TODO add API function to control this via GG
        // config)
        SG_GC();

        // Handle commands from graphics thread
        FlushGraphicsToAudioCQ();

        // Handle async file dialog results
        // disabling for now
        // processAsyncFileDialogResults();

        // clear audio frame arena
        Arena::clear(&audio_frame_arena);
    }
}

static void chugl_GraphicsShredUnregister(Chuck_VM_Shred* SHRED)
{
    // do nothing if this is not a graphics shred
    if (!Sync_IsShredRegistered(SHRED)) return;

    // remove from registered list
    Sync_UnregisterShred(SHRED);

    // if this is the last graphics shred, close the window
    if (Sync_NumShredsRegistered() == 0) {
        CQ_PushCommand_WindowClose();
    }

    // if this would have been the one to trigger graphics thread wakeup, do it
    // now
    {
        spinlock::lock(&waitingShredsLock);
        chugl_GraphicsShredPerformNextFrameUpdate(SHRED);
    }
}

// called when shred is taken out of circulation for any reason
// e.g. reached end, removed, VM cleared, etc.
CK_DLL_SHREDS_WATCHER(chugl_shred_on_destroy_listener)
{
    // double check
    ASSERT(CODE == ckvm_shreds_watch_REMOVE);
    chugl_GraphicsShredUnregister(SHRED);
}

CK_DLL_SFUN(chugl_next_frame)
{
    // extract CglEvent from obj
    // TODO: workaround bug where create() object API is not calling
    // preconstructors
    // https://trello.com/c/JwhVQEpv/48-cglnextframe-now-not-calling-preconstructor-of-cglupdate

    g_chugl_window_initialized = true;

    if (!Sync_HasShredWaited(SHRED))
        API->vm->throw_exception(
          "NextFrameNotWaitedOnViolation",
          "You are calling .nextFrame() without chucking to now!\n"
          "Please replace this line with .nextFrame() => now;",
          SHRED);

    RETURN->v_object = (Chuck_Object*)Event_Get(CHUGL_EventType::NEXT_FRAME, API, VM);

    // register shred and set has-waited flag to false
    Sync_RegisterShred(SHRED);

    // bugfix: grabbing this lock prevents race with render thread
    // broadcasting nextFrameEvent and setting waitingShreds to 0.
    // Unlocked in event_next_frame_waiting_on after shred has
    // been added to the nextFrameEvent waiting queue.
    // Render thread holds this lock when broadcasting + setting waitingShreds
    // to 0
    spinlock::lock(&waitingShredsLock);
}

//-----------------------------------------------------------------------------
// this is called by chuck VM at the earliest point when a shred begins to wait
// on an Event used to catch GG.nextFrame() => now; on one or more shreds once
// all expected shreds are waiting on GG.nextFrame(), this function signals the
// graphics-side
//-----------------------------------------------------------------------------
CK_DLL_MFUN(event_next_frame_waiting_on)
{
    ++waitingShreds;
    chugl_GraphicsShredPerformNextFrameUpdate(SHRED);
    Sync_MarkShredWaited(SHRED);
}

CK_DLL_SFUN(chugl_gc)
{
    SG_GC();
}

CK_DLL_SFUN(chugl_get_scene)
{
    RETURN->v_object = SG_GetScene(gg_config.mainScene)->ckobj;
}

static void chugl_set_scene_impl(SG_Scene* sg_scene)
{
    SG_ID prev_scene_id = gg_config.mainScene;
    // bump refcount on new scene
    SG_AddRef(sg_scene);
    // assign new scene
    gg_config.mainScene = sg_scene ? sg_scene->id : 0;
    // decrement refcount on old scene
    SG_DecrementRef(prev_scene_id);

    // update main camera
    gg_config.mainCamera = sg_scene ? sg_scene->desc.main_camera_id : 0;
}

CK_DLL_SFUN(chugl_set_scene)
{
    // get new scene
    Chuck_Object* new_scene = GET_NEXT_OBJECT(ARGS);
    SG_Scene* sg_scene
      = new_scene ? SG_GetScene(OBJ_MEMBER_UINT(new_scene, component_offset_id)) : NULL;
    chugl_set_scene_impl(sg_scene);
}

CK_DLL_SFUN(chugl_set_fps)
{
    gg_config.fixed_timestep_fps = GET_NEXT_INT(ARGS);
    CQ_PushCommand_SetFixedTimestep(gg_config.fixed_timestep_fps);
}

CK_DLL_SFUN(chugl_get_fps)
{
    RETURN->v_float = CHUGL_Window_fps();
    return;
}

CK_DLL_SFUN(chugl_get_dt)
{
    RETURN->v_float = g_last_dt;
}

CK_DLL_SFUN(chugl_get_frame_count)
{
    RETURN->v_uint = g_frame_count;
}

CK_DLL_SFUN(chugl_get_root_pass)
{
    RETURN->v_object = SG_GetPass(gg_config.root_pass_id)->ckobj;
}

CK_DLL_SFUN(chugl_get_default_scene_pass)
{
    RETURN->v_object = SG_GetPass(gg_config.default_scene_pass_id)->ckobj;
}

CK_DLL_SFUN(chugl_get_default_output_pass)
{
    RETURN->v_object = SG_GetPass(gg_config.default_output_pass_id)->ckobj;
}

CK_DLL_SFUN(chugl_get_default_bloom_pass)
{
    RETURN->v_object = SG_GetPass(gg_config.default_bloom_pass_id)->ckobj;
}

CK_DLL_SFUN(chugl_set_bloom)
{
    bool connect                 = GET_NEXT_INT(ARGS);
    SG_Pass* default_scene_pass  = SG_GetPass(gg_config.default_scene_pass_id);
    SG_Pass* default_output_pass = SG_GetPass(gg_config.default_output_pass_id);
    SG_Pass* default_bloom_pass  = SG_GetPass(gg_config.default_bloom_pass_id);
    SG_Material* material = SG_GetMaterial(default_output_pass->screen_material_id);
    if (connect) {
        SG_Pass::connect(default_scene_pass, default_bloom_pass);
        SG_Pass::connect(default_bloom_pass, default_output_pass);

        // connect scenePass output texture to bloomPass input
        SG_Pass::bloomInputRenderTexture(
          default_bloom_pass, SG_GetTexture(default_scene_pass->color_target_id));

        // connect bloomPass output texture to outputPass input input
        SG_Material::setTexture(
          material, 0,
          SG_GetTexture(default_bloom_pass->bloom_output_render_texture_id));
    } else {
        SG_Pass::connect(default_scene_pass, default_output_pass);
        SG_Material::setTexture(material, 0,
                                SG_GetTexture(default_scene_pass->color_target_id));
    }
    CQ_PushCommand_MaterialSetUniform(material, 0);
    CQ_PushCommand_PassUpdate(default_scene_pass);
    CQ_PushCommand_PassUpdate(default_output_pass);
    CQ_PushCommand_PassUpdate(default_bloom_pass);
}

CK_DLL_SFUN(chugl_get_auto_update_scenegraph)
{
    RETURN->v_int = gg_config.auto_update_scenegraph ? 1 : 0;
}

CK_DLL_SFUN(chugl_set_auto_update_scenegraph)
{
    gg_config.auto_update_scenegraph = (GET_NEXT_INT(ARGS) != 0);
}

CK_DLL_SFUN(chugl_get_default_camera)
{
    RETURN->v_object = SG_GetCamera(gg_config.mainCamera)->ckobj;
}

CK_DLL_SFUN(chugl_set_log_level)
{
    log_set_level(GET_NEXT_INT(ARGS));
}

CK_DLL_SFUN(chugl_get_window_width)
{
    RETURN->v_float = CHUGL_Window_WindowSize().x;
}

CK_DLL_SFUN(chugl_get_window_height)
{
    RETURN->v_float = CHUGL_Window_WindowSize().y;
}

CK_DLL_SFUN(chugl_get_mouse_x)
{
    RETURN->v_float = CHUGL_Mouse_Position().x;
}

CK_DLL_SFUN(chugl_get_mouse_y)
{
    RETURN->v_float = CHUGL_Mouse_Position().y;
}

CK_DLL_SFUN(chugl_get_frame_width)
{
    RETURN->v_float = CHUGL_Window_FramebufferSize().x;
}

CK_DLL_SFUN(chugl_get_frame_height)
{
    RETURN->v_float = CHUGL_Window_FramebufferSize().y;
}

CK_DLL_SFUN(chugl_unregister_shred)
{
    chugl_GraphicsShredUnregister(SHRED);
}

// ============================================================================
// Native File Dialog
// ============================================================================

// using separate sync mechanism here instead of command queue because
// we want FileDialog to work even if there is no graphics window and
// GG.nextFrame() is never called

static spinlock file_dialog_lock;
static Arena file_dialog_results = {};

enum FileDialogType {
    FileDialog_Open = 0,
};

static t_CKINT open_file_event_file_array_offset = 0;

struct FileDialogArgs {
};

struct FileDialogResult {
    FileDialogType type;

    // Open File Event
    Chuck_Event* event;
    char* files_MALLOC;
    int allow_multiple_selects;
    // eventually add filter patterns
};

void processAsyncFileDialogResults()
{
    CK_DL_API API = g_chuglAPI;
    spinlock::lock(&file_dialog_lock);
    int num_results = ARENA_LENGTH(&file_dialog_results, FileDialogResult);
    for (int i = 0; i < num_results; ++i) {
        FileDialogResult* result
          = ARENA_GET_TYPE(&file_dialog_results, FileDialogResult, i);
        switch (result->type) {
            case FileDialog_Open: {
                Chuck_ArrayInt* file_ck_arr = (Chuck_ArrayInt*)OBJ_MEMBER_OBJECT(
                  (Chuck_Object*)result->event, open_file_event_file_array_offset);
                // update string array
                if (result->allow_multiple_selects) {
                    char* start = result->files_MALLOC;
                    char* delim = start;
                    while (start) {
                        delim = strchr(start, '|');
                        if (delim) *delim = 0;
                        g_chuglAPI->object->array_int_push_back(
                          file_ck_arr, (t_CKINT)chugin_createCkString(start, false));
                        start = delim;
                        if (start) ++start;
                    }
                } else {
                    g_chuglAPI->object->array_int_push_back(
                      file_ck_arr,
                      (t_CKINT)chugin_createCkString(result->files_MALLOC, false));
                }
                CK_SAFE_FREE(result->files_MALLOC);
                // broadcast event
                Event_Broadcast(result->event);
            } break;
            default: UNREACHABLE;
        }
    }
    Arena::clear(&file_dialog_results);
    spinlock::unlock(&file_dialog_lock);
}

/* This is the child thread function */
int OpenFileDialogThread(void* arg)
{
    Chuck_Event* event = (Chuck_Event*)arg;

    char* files_copy = strdup(tinyfd_openFileDialog(NULL, NULL, 0, NULL, NULL, 1));

    spinlock::lock(&file_dialog_lock);
    FileDialogResult* result
      = ARENA_PUSH_ZERO_TYPE(&file_dialog_results, FileDialogResult);
    result->type                   = FileDialog_Open;
    result->event                  = event;
    result->allow_multiple_selects = 1;
    result->files_MALLOC           = files_copy;
    spinlock::unlock(&file_dialog_lock);

    /* in case of multiple files, the separator is | */
    /* returns NULL on cancel */
    return 0;
}

// #define thrd_error    0 /**< The requested operation failed */
// #define thrd_success  1 /**< The requested operation succeeded */
// #define thrd_timeout  2 /**< The time specified in the call was reached without
// acquiring the requested resource */ #define thrd_busy     3 /**< The requested
// operation failed because a tesource requested by a test and return function is
// already in use */ #define thrd_nomem    4 /**< The requested operation failed because
// it was unable to allocate memory */

Chuck_Object* chugl_create_file_dialog_event(FileDialogType type, Chuck_VM_Shred* shred)
{
    Chuck_Object* event = NULL;
    CK_DL_API API       = g_chuglAPI;

    switch (type) {
        case FileDialog_Open: {
            event = chugin_createCkObj("OpenFileEvent", false, shred);
            OBJ_MEMBER_OBJECT(event, open_file_event_file_array_offset)
              = chugin_createCkObj(g_chuck_types.string_array, true);
        } break;
        default: UNREACHABLE;
    }
    return event;
}

CK_DLL_SFUN(chugl_open_file_dialog_async)
{
    Chuck_Object* event = chugl_create_file_dialog_event(FileDialog_Open, SHRED);
    thrd_t t;
    if (thrd_create(&t, OpenFileDialogThread, event) != thrd_success) {
        // TODO error msg

        // char* file       = tinyfd_openFileDialog(NULL, NULL, 0, NULL, NULL, 0);
        // RETURN->v_object = (Chuck_Object*)chugin_createCkString(file, false);
    }

    RETURN->v_object = event;
}

CK_DLL_SFUN(chugl_open_file_dialog)
{
    Chuck_String* ck_str_default_path = GET_NEXT_STRING(ARGS);

    const char* default_path
      = ck_str_default_path ? API->object->str(ck_str_default_path) : NULL;

    char* file = tinyfd_openFileDialog(NULL, default_path, 0, NULL, NULL, 0);
    if (file) {
        RETURN->v_object = (Chuck_Object*)chugin_createCkString(file, false);
    } else {
        RETURN->v_object = NULL;
    }

    // char * tinyfd_openFileDialog(
    // 	char const * aTitle, /* NULL or "" */
    // 	char const * aDefaultPathAndOrFile, /* NULL or "" , ends with / to set only a
    // directory */ 	int aNumOfFilterPatterns , /* 0 (2 in the following example) */
    // char const * const * aFilterPatterns, /* NULL or char const *
    // lFilterPatterns[2]={"*.png","*.jpg"}; */ 	char const *
    // aSingleFilterDescription,
    // /* NULL or "image files" */ 	int aAllowMultipleSelects ) ; /* 0 or 1 */
    /* in case of multiple files, the separator is | */
    /* returns NULL on cancel */
}

CK_DLL_SFUN(chugl_save_file_dialog_ex)
{
    Chuck_String* ck_str_default_path = GET_NEXT_STRING(ARGS);

    const char* default_path
      = ck_str_default_path ? API->object->str(ck_str_default_path) : NULL;

    char* save_filepath = tinyfd_saveFileDialog(NULL, default_path, 0, NULL, NULL);
    if (save_filepath) {
        RETURN->v_object = (Chuck_Object*)chugin_createCkString(save_filepath, false);
    } else {
        RETURN->v_object = NULL;
    }
}

CK_DLL_SFUN(chugl_select_folder_dialog)
{
    Chuck_String* ck_str_default_path = GET_NEXT_STRING(ARGS);

    const char* default_path
      = ck_str_default_path ? API->object->str(ck_str_default_path) : NULL;

    char* save_filepath = tinyfd_selectFolderDialog(NULL, default_path);
    if (save_filepath) {
        RETURN->v_object = (Chuck_Object*)chugin_createCkString(save_filepath, false);
    } else {
        RETURN->v_object = NULL;
    }
}

// ============================================================================
// nocheckin
// ============================================================================
CK_DLL_SFUN(chugl_check_vtable_offset)
{
    RETURN->v_int                  = -1;
    Chuck_Object* ckobj            = GET_NEXT_OBJECT(ARGS);
    Chuck_String* field_name_ckstr = GET_NEXT_STRING(ARGS);
    if (!ckobj || !field_name_ckstr) return;

    const char* field_name = API->object->str(field_name_ckstr);

    // find the offset for update
    RETURN->v_int
      = API->type->get_vtable_offset(VM, API->object->get_type(ckobj), field_name);
}

// after init components have been created (default camera, scene etc)
// call this function to make the necessary scenegraph/rendergraph connections.
// useful for resetting state e.g. between examples
static void chugl_init_default_setup_impl()
{
    // TODO set camera defaults here
    SG_Pass* root_pass   = SG_GetPass(gg_config.root_pass_id);
    SG_Pass* render_pass = SG_GetPass(gg_config.default_scene_pass_id);
    SG_Pass* output_pass = SG_GetPass(gg_config.default_output_pass_id);
    SG_Pass* bloom_pass  = SG_GetPass(gg_config.default_bloom_pass_id);

    // scene
    Chuck_Object* scene_ckobj
      = chugin_createCkObj(SG_CKNames[SG_COMPONENT_SCENE], false);
    SG_Scene* scene = ulib_scene_create(scene_ckobj, true, false);
    chugl_set_scene_impl(scene);

    ulib_component_set_name(root_pass, "ChuGL RootPass");

    SG_Pass::scene(render_pass, scene);
    ulib_component_set_name(render_pass, "ChuGL Default ScenePass");

    // enable MSAA by default
    render_pass->scene_pass_msaa = 1;

    // connect root to renderPass
    SG_Pass::connect(root_pass, render_pass);

    // set default render texture as output of render pass
    SG_Texture* render_texture
      = SG_GetTexture(g_builtin_textures.default_render_texture_id);
    SG_Pass::colorTarget(render_pass, render_texture);

    ulib_component_set_name(output_pass, "ChuGL Default OutputPass");

    // connect renderPass to outputPass
    SG_Pass::connect(render_pass, output_pass);

    ulib_component_set_name(bloom_pass, "ChuGL Default BloomPass");

    // set render texture as input to output pass
    SG_Material* material = SG_GetMaterial(output_pass->screen_material_id);
    SG_Material::setTexture(material, 0, render_texture);
    CQ_PushCommand_MaterialSetUniform(material, 0);

    // update all passes over cq
    CQ_PushCommand_PassUpdate(root_pass);
    CQ_PushCommand_PassUpdate(render_pass);
    CQ_PushCommand_PassUpdate(output_pass);
    CQ_PushCommand_PassUpdate(bloom_pass);

    // default to 60fps
    gg_config.fixed_timestep_fps = 60;
    CQ_PushCommand_SetFixedTimestep(gg_config.fixed_timestep_fps);
    gg_config.auto_update_scenegraph = true;
}

CK_DLL_SFUN(chugl_reset_to_default)
{
    chugl_init_default_setup_impl();
}

CK_DLL_SFUN(chugl_stats)
{
    Chuck_Object* stats_obj = chugin_createCkObj("ChuGL_Stats", false, SHRED);

    OBJ_MEMBER_INT(stats_obj, chugl_stats_xform_count_offset)
      = ARENA_LENGTH(&SG_XformArena, SG_Transform); // includes base GGen AND GModel
    OBJ_MEMBER_INT(stats_obj, chugl_stats_scenes_count_offset)
      = ARENA_LENGTH(&SG_SceneArena, SG_Scene);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_geo_count_offset)
      = ARENA_LENGTH(&SG_GeoArena, SG_Geometry);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_shader_count_offset)
      = ARENA_LENGTH(&SG_ShaderArena, SG_Shader);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_material_count_offset)
      = ARENA_LENGTH(&SG_MaterialArena, SG_Material);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_texture_count_offset)
      = ARENA_LENGTH(&SG_TextureArena, SG_Texture);
    // awkward that text and mesh are grouped together...
    OBJ_MEMBER_INT(stats_obj, chugl_stats_mesh_count_offset)
      = ARENA_LENGTH(&SG_MeshArena, SG_Mesh) + ARENA_LENGTH(&SG_TextArena, SG_Text);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_camera_count_offset)
      = ARENA_LENGTH(&SG_CameraArena, SG_Camera);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_pass_count_offset)
      = ARENA_LENGTH(&SG_PassArena, SG_Pass);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_buffer_count_offset)
      = ARENA_LENGTH(&SG_BufferArena, SG_Buffer);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_light_count_offset)
      = ARENA_LENGTH(&SG_LightArena, SG_Light);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_video_count_offset)
      = ARENA_LENGTH(&SG_VideoArena, SG_Video);
    OBJ_MEMBER_INT(stats_obj, chugl_stats_webcam_count_offset)
      = ARENA_LENGTH(&SG_WebcamArena, SG_Webcam);

    OBJ_MEMBER_INT(stats_obj, chugl_stats_xform_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_TRANSFORM];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_scenes_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_SCENE];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_geo_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_GEOMETRY];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_shader_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_SHADER];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_material_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_MATERIAL];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_texture_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_TEXTURE];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_mesh_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_MESH];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_camera_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_CAMERA];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_pass_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_PASS];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_buffer_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_BUFFER];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_light_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_LIGHT];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_video_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_VIDEO];
    OBJ_MEMBER_INT(stats_obj, chugl_stats_webcam_free_count_offset)
      = SG_ComponentFreeCounts[SG_COMPONENT_WEBCAM];

    RETURN->v_object = stats_obj;
}

// ============================================================================
// Chudata Impl
// inspired by https://rxi.github.io/a_simple_serialization_system.html
// ============================================================================

enum ChudataType : u8 {
    Chudata_Error,
    Chudata_Int,
    Chudata_Str,
    Chudata_Float,
};

const char* chudata_typenames[] = {
	"empty",
	"int",
	"string",
  "float",
};

struct ChudataVal {
    ChudataType type;
    union {
      t_CKINT i;
      char* str_OWNED;
      t_CKFLOAT f;
    } as;
};

struct Chudata {
    char* path_OWNED;
    ChudataVal data[256];

    static void save(Chudata* c) {
		if (c->path_OWNED == NULL) {
			log_warn("Chudata.save() failed. You must call Chudata.load(string filepath) first.");
			return;
		}

		FILE* fp = fopen(c->path_OWNED, "w");

		for (int i = 0; i < ARRAY_LENGTH(c->data); ++i) {
			ChudataVal val = c->data[i];
			
			// write idx byte
			ASSERT(i < 256);
			u8 idx = i;
			fwrite(&idx, 1, 1, fp);
			// write tag byte
			fwrite(&val.type, 1, 1, fp);
			// write value
			switch (val.type) {
				case Chudata_Error: {
					// write nothing.
					// needed because emscripten idbfs doesn't properly clear data
				} break;
				case Chudata_Int: {
					fwrite(&val.as.i, sizeof(val.as.i), 1, fp);
				} break;
				case Chudata_Str: {
					size_t len = strlen(val.as.str_OWNED);
					fwrite(val.as.str_OWNED, 1, len, fp);     // write string
					uint8_t null = 0;
					fwrite(&null, 1, 1, fp);                  // write null-terminator
					// fwrite(&val.len, sizeof(val.len), 1, w->fp); // write length
				} break;
				case Chudata_Float: {
					fwrite(&val.as.f, sizeof(val.as.f), 1, fp);
				} break;
				default: break;
			}
		}

        fclose(fp);
    }

    static void clear(Chudata* c) {
        // free all strings
        for (int i = 0; i < ARRAY_LENGTH(c->data); ++i) {
            if (c->data[i].type == Chudata_Str) {
                free(c->data[i].as.str_OWNED);
            }
			c->data[i] = {};
        }
    }

    static void load(Chudata* c, const char* path) {
		// clear prev data
		clear(c);
		// free filepath
		free(c->path_OWNED);
		c->path_OWNED = strdup(path);

        if (c->path_OWNED == NULL || c->path_OWNED[0] == 0) return;

		FILE* file = fopen(c->path_OWNED, "r");
		if (file == NULL) return;

		fseek(file, 0, SEEK_END);
		size_t filesize = ftell(file);
		fseek(file, 0, SEEK_SET);

		char* data = (char*)malloc(filesize);

		fread(data, 1, filesize, file);
		fclose(file);

		int cur = 0;
		while (cur < filesize) {
			// read array index
			int i = 0;
			memcpy(&i, data+cur, 1);
			ASSERT(i >= 0 && i < ARRAYSIZE(c->data));
			cur += 1;
			
			// read data type
			memcpy(&c->data[i].type, data+cur, 1);
			cur++;

			switch (c->data[i].type) {
				case Chudata_Error: {
					// empty, do nothing
					// needed because emscripten idbfs won't properly clear files on fopen("w")...
				} break;
				case Chudata_Int: {
					memcpy(
						&c->data[i].as.i,
						data+cur,
						sizeof(c->data[i].as.i)
					);
					cur += sizeof(c->data[i].as.i);
				} break;
				case Chudata_Str: {
					size_t len = strlen(data + cur);
					if (len > 0) {
						c->data[i].as.str_OWNED = strdup(data+cur);
					}
					cur += len + 1;
				} break;
				case Chudata_Float: {
					t_CKFLOAT* dst = &c->data[i].as.f;
					memcpy(dst, data+cur, sizeof(*dst));
					cur += sizeof(*dst);
				} break;
				default: {
					// bad type
					// ok &= false;
					ASSERT(false);
				} break;
			}
		}

		free(data);
    }

	static bool validate(t_CKINT idx) {
		if (idx < 0 || idx > 255) {
			log_warn("Chudata invalid idx: %d. Must be within [0,%d]", idx, 255);
			return false;
		}
		return true;
	}

	static void set(Chudata* c, int idx, void* val, ChudataType type) {
		if (!validate(idx)) return;
		if (c->path_OWNED == NULL) {
			log_warn("Chudata.set() failed. You must call Chudata.load(string filepath) first.");
			return;
		}
		
		// free pre-existing stuff
		if (c->data[idx].type == Chudata_Str) {
			free(c->data[idx].as.str_OWNED);
		}

		c->data[idx].type = type;
		switch (type) {
			case Chudata_Int: {
				c->data[idx].as.i = *(t_CKINT*)val;
			} break;
			case Chudata_Str: {
				c->data[idx].as.str_OWNED = strdup((char*)val);
			} break;
			case Chudata_Float: {
				c->data[idx].as.f = *(t_CKFLOAT*)val;
			} break;
			default: ASSERT(false);
		}
	}

	static void seti(Chudata* c, int idx, t_CKINT val) { set(c, idx, &val, Chudata_Int); }
	static void sets(Chudata* c, int idx, const char* str) { set(c, idx, (void*) str, Chudata_Str); }
	static void setf(Chudata* c, int idx, t_CKFLOAT val) { set(c, idx, &val, Chudata_Float); }
};

static Chudata chudata;

static bool chudata_validate_type(t_CKINT idx, ChudataType type) {
	if (!Chudata::validate(idx)) return false;
	ChudataType existing_type =	chudata.data[idx].type;
	if (existing_type != Chudata_Error && existing_type != type) {
		log_warn("Chudata.get(%d) expected type %s but found %s. Returning zero value.", idx, chudata_typenames[type], chudata_typenames[existing_type]);
        return false;
	}
	return true;
}

CK_DLL_SFUN(chudata_load) {
    const char* filepath = API->object->str(GET_NEXT_STRING(ARGS));

#ifdef __EMSCRIPTEN__
	char idbfs_filepath[256] = {};
	static const char* IDBFS_MOUNT = "/persist/chudata";

	// check path size bounds
	if (strlen(filepath) >= sizeof(idbfs_filepath) - strlen(IDBFS_MOUNT)) {
		log_warn("Chudata.load(string path) has a length limit of 240 characters, but the provided path has length %i. Aborting.", 
			(int) strlen(filepath));
        return;
	}

	if (filepath[0] == '/') {
		snprintf(idbfs_filepath, sizeof(idbfs_filepath), "%s%s", IDBFS_MOUNT, filepath);
	} else {
		snprintf(idbfs_filepath, sizeof(idbfs_filepath), "%s/%s", IDBFS_MOUNT, filepath);
	}
	Chudata::load(&chudata, idbfs_filepath);
#else
	Chudata::load(&chudata, filepath);
#endif

}

CK_DLL_SFUN(chudata_set_int) {
	t_CKINT idx = GET_NEXT_INT(ARGS);
	t_CKINT val = GET_NEXT_INT(ARGS);
	Chudata::seti(&chudata, idx, val);
}


CK_DLL_SFUN(chudata_clear) { Chudata::clear(&chudata); }

CK_DLL_SFUN(chudata_get_int) {
	t_CKINT idx = GET_NEXT_INT(ARGS);
	if (!chudata_validate_type(idx, Chudata_Int)) return;

	RETURN->v_int = chudata.data[idx].as.i;
}

CK_DLL_SFUN(chudata_get_str) {
	t_CKINT idx = GET_NEXT_INT(ARGS);
	RETURN->v_string = NULL;
	if (!chudata_validate_type(idx, Chudata_Str)) {
		return;
	}

	if (chudata.data[idx].as.str_OWNED != NULL) {
		RETURN->v_string = chugin_createCkString(chudata.data[idx].as.str_OWNED, false);
	}
}

CK_DLL_SFUN(chudata_set_str) {
	t_CKINT idx = GET_NEXT_INT(ARGS);
    const char* val = API->object->str(GET_NEXT_STRING(ARGS));
	Chudata::sets(&chudata, idx, val);
}


CK_DLL_SFUN(chudata_set_float) {
	t_CKINT idx = GET_NEXT_INT(ARGS);
	t_CKFLOAT val = GET_NEXT_FLOAT(ARGS);
	Chudata::setf(&chudata, idx, val);
}

CK_DLL_SFUN(chudata_get_float) {
	t_CKINT idx = GET_NEXT_INT(ARGS);
	if (!chudata_validate_type(idx, Chudata_Float)) return;

	RETURN->v_float = chudata.data[idx].as.f;
}

CK_DLL_SFUN(chudata_save) { 
	Chudata::save(&chudata);
}

// ============================================================================
// Chugin entry point
// ============================================================================
CK_DLL_QUERY(ChuGL)
{
    // set log level
#ifdef CHUGL_RELEASE
    log_set_level(LOG_WARN); // only log errors and fatal in release mode
#endif

    // remember
    g_chuglVM  = QUERY->ck_vm(QUERY);
    g_chuglAPI = QUERY->ck_api(QUERY);

    { // cache common chuck types
        g_chuck_types.int_array    = g_chuglAPI->type->lookup(g_chuglVM, "int[]");
        g_chuck_types.float_array  = g_chuglAPI->type->lookup(g_chuglVM, "float[]");
        g_chuck_types.string_array = g_chuglAPI->type->lookup(g_chuglVM, "string[]");
        g_chuck_types.vec2_array   = g_chuglAPI->type->lookup(g_chuglVM, "vec2[]");
        g_chuck_types.vec3_array   = g_chuglAPI->type->lookup(g_chuglVM, "vec3[]");
        g_chuck_types.vec4_array   = g_chuglAPI->type->lookup(g_chuglVM, "vec4[]");
    }

    // audio frame arena
    Arena::init(&audio_frame_arena, 64 * KILOBYTE);

    // initialize component pool
    // TODO: have a single ChuGL_Context that manages this all
    SG_Init(g_chuglAPI);
    CQ_Init();

    // set up for main thread hook, for running ChuGL on the main thread
    hook = QUERY->create_main_thread_hook(QUERY, chugl_main_loop_hook,
                                          chugl_main_loop_quit, NULL);

    // initialize ChuGL API ========================================
    { // chugl events
        // triggered by main render thread after deepcopy is complete, and safe
        // for chuck to begin updating the scene graph (intentionally left out
        // of CKDocs)
        QUERY->begin_class(QUERY, "NextFrameEvent", "Event");
        DOC_CLASS(
          "Don't instantiate this class directly. Use GG.nextFrame() => now; "
          "instead.");
        ADD_EX("basic/gameloop.ck");

        // no destructor for singleton
        chugl_next_frame_event_data_offset
          = QUERY->add_mvar(QUERY, "int", "@next_frame_event_data", false);

        QUERY->add_mfun(QUERY, event_next_frame_waiting_on, "void", "waiting_on");
        QUERY->end_class(QUERY);
    }

    { // chugl stats
        BEGIN_CLASS("ChuGL_Stats", "Object");
        DOC_CLASS(
          "Returned by GG.stats(). Contains stats about the memory usage and other "
          "under-the-hood metrics of ChuGL since startup");

        chugl_stats_xform_count_offset    = MVAR("int", "ggen_count", false);
        chugl_stats_scenes_count_offset   = MVAR("int", "gscene_count", false);
        chugl_stats_geo_count_offset      = MVAR("int", "geometry_count", false);
        chugl_stats_shader_count_offset   = MVAR("int", "shader_count", false);
        chugl_stats_material_count_offset = MVAR("int", "material_count", false);
        chugl_stats_texture_count_offset  = MVAR("int", "texture_count", false);
        chugl_stats_mesh_count_offset     = MVAR("int", "mesh_count", false);
        chugl_stats_camera_count_offset   = MVAR("int", "gcamera_count", false);
        chugl_stats_pass_count_offset     = MVAR("int", "gpass_count", false);
        chugl_stats_buffer_count_offset   = MVAR("int", "buffer_count", false);
        chugl_stats_light_count_offset    = MVAR("int", "glight_count", false);
        // chugl_stats_model_count_offset    = MVAR("int", "gmodel_count", false);
        chugl_stats_video_count_offset  = MVAR("int", "video_count", false);
        chugl_stats_webcam_count_offset = MVAR("int", "webcam_count", false);

        chugl_stats_xform_free_count_offset  = MVAR("int", "ggen_free_count", false);
        chugl_stats_scenes_free_count_offset = MVAR("int", "gscene_free_count", false);
        chugl_stats_geo_free_count_offset = MVAR("int", "geometry_free_count", false);
        chugl_stats_shader_free_count_offset = MVAR("int", "shader_free_count", false);
        chugl_stats_material_free_count_offset
          = MVAR("int", "material_free_count", false);
        chugl_stats_texture_free_count_offset
          = MVAR("int", "texture_free_count", false);
        chugl_stats_mesh_free_count_offset   = MVAR("int", "mesh_free_count", false);
        chugl_stats_camera_free_count_offset = MVAR("int", "gcamera_free_count", false);
        chugl_stats_pass_free_count_offset   = MVAR("int", "gpass_free_count", false);
        chugl_stats_buffer_free_count_offset = MVAR("int", "buffer_free_count", false);
        chugl_stats_light_free_count_offset  = MVAR("int", "glight_free_count", false);
        chugl_stats_video_free_count_offset  = MVAR("int", "video_free_count", false);
        chugl_stats_webcam_free_count_offset = MVAR("int", "webcam_free_count", false);

        END_CLASS();
    }

    { // ChuGL persistent data API
        BEGIN_CLASS("Chudata", "Object");
        DOC_CLASS("(hidden)");
        // DOC_CLASS(
        //   "Helper for persistent data storage. Can be used for e.g. saving high scores. "
        //   "Inspired by Pico8's cartdata API. "
        // );
        // DOC_FUNC(
        //   "Creates a data storage object based on the file `.chudata.chud`. To avoid collisions "
        //   "it's advisable to use Chudata(string filename) with your own unique name."
        // );

        SFUN(chudata_load, "void", "load");
        ARG("string", "path");
        DOC_FUNC(
			"Load and create a data storage object located at `path`. You must first call this function to init Chudata. "
		);

        SFUN(chudata_set_int, "void", "set");
        ARG("int", "index");
        ARG("int", "val");
        DOC_FUNC("Store val at index. Index must be 0-255. Must call Chudata.load(string) first. ");

        SFUN(chudata_get_int, "int", "geti");
        ARG("int", "index");
        DOC_FUNC("Get the int stored at index. Index must be 0-255. Must call Chudata.load(string) first. ");

        SFUN(chudata_set_str, "void", "set");
        ARG("int", "index");
        ARG("string", "str");
        DOC_FUNC("Store val at index. Index must be 0-255. Must call Chudata.load(string) first. ");

        SFUN(chudata_get_str, "string", "gets");
        ARG("int", "index");
        DOC_FUNC("Get the string stored at index. Index must be 0-255. Must call Chudata.load(string) first. ");

        SFUN(chudata_set_float, "void", "set");
        ARG("int", "index");
        ARG("float", "val");
        DOC_FUNC("Store val at index. Index must be 0-255. Must call Chudata.load(string) first. ");

        SFUN(chudata_get_float, "float", "getf");
        ARG("int", "index");
        DOC_FUNC("Get the float stored at index. Index must be 0-255. Must call Chudata.load(string) first. ");

        SFUN(chudata_clear, "void", "clear");
        DOC_FUNC("Clears all loaded data. Call Chudata.save() to commit these changes");

        SFUN(chudata_save, "void", "save");
        DOC_FUNC("Flushes and saves data to the file specified in Chudata.load(string). Must call Chudata.load(string) first.");

        END_CLASS();
    }

    { // create default ckobjs
        g_builtin_ckobjs.empty_float_array = chugin_createCkFloatArray(NULL, 0, true);

        float init_2d_pos[2] = { 0.0f, 0.0f };
        g_builtin_ckobjs.init_2d_pos
          = chugin_createCkFloatArray(init_2d_pos, ARRAY_LENGTH(init_2d_pos), true);

        glm::vec3 white_color = glm::vec3(1.0f);
        g_builtin_ckobjs.init_white_color
          = chugin_createCkFloat3Array(&white_color, 1, true);

        float white_pixel_data[4]         = { 1.0f, 1.0f, 1.0f, 1.0f };
        g_builtin_ckobjs.white_pixel_data = chugin_createCkFloatArray(
          white_pixel_data, ARRAY_LENGTH(white_pixel_data), true);

        float black_pixel_data[4]         = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_builtin_ckobjs.black_pixel_data = chugin_createCkFloatArray(
          black_pixel_data, ARRAY_LENGTH(black_pixel_data), true);

        float normal_pixel_data[4]         = { 0.5f, 0.5f, 1.0f, 1.0f };
        g_builtin_ckobjs.normal_pixel_data = chugin_createCkFloatArray(
          normal_pixel_data, ARRAY_LENGTH(normal_pixel_data), true);

        float magenta_pixel_data[4]         = { 1.0f, 0.0f, 1.0f, 1.0f };
        g_builtin_ckobjs.magenta_pixel_data = chugin_createCkFloatArray(
          magenta_pixel_data, ARRAY_LENGTH(magenta_pixel_data), true);

        float default_cubemap_data[4 * 6] = {};
        for (int i = 0; i < 6; i++) {
            default_cubemap_data[i * 4 + 0] = 1.0f;
            default_cubemap_data[i * 4 + 1] = 1.0f;
            default_cubemap_data[i * 4 + 2] = 1.0f;
            default_cubemap_data[i * 4 + 3] = 1.0f;
        }
        g_builtin_ckobjs.default_cube_map_data = chugin_createCkFloatArray(
          default_cubemap_data, ARRAY_LENGTH(default_cubemap_data), true);

        // builtin shader includes
        g_builtin_ckobjs.FRAME_UNIFORMS
          = chugin_createCkString(shader_table["FRAME_UNIFORMS"].c_str(), true);
        g_builtin_ckobjs.LIGHTING_UNIFORMS
          = chugin_createCkString(shader_table["LIGHTING_UNIFORMS"].c_str(), true);
        g_builtin_ckobjs.DRAW_UNIFORMS
          = chugin_createCkString(shader_table["DRAW_UNIFORMS"].c_str(), true);
        g_builtin_ckobjs.STANDARD_VERTEX_INPUT
          = chugin_createCkString(shader_table["STANDARD_VERTEX_INPUT"].c_str(), true);
        g_builtin_ckobjs.STANDARD_VERTEX_OUTPUT
          = chugin_createCkString(shader_table["STANDARD_VERTEX_OUTPUT"].c_str(), true);
        g_builtin_ckobjs.STANDARD_VERTEX_SHADER
          = chugin_createCkString(shader_table["STANDARD_VERTEX_SHADER"].c_str(), true);

        // default empty string array for dropped files
        g_dropped_files
          = (Chuck_ArrayInt*)chugin_createCkObj(g_chuck_types.string_array, true);
    }

    ulib_color_query(QUERY);
    ulib_box2d_query(QUERY);

    ulib_window_query(QUERY);
    ulib_component_query(QUERY);
    ulib_texture_query(QUERY);
    ulib_ggen_query(QUERY);
    ulib_light_query(QUERY);
    ulib_imgui_query(QUERY);
    ulib_camera_query(QUERY);
    ulib_buffer_query(QUERY);
    ulib_geometry_query(QUERY);
    ulib_material_query(QUERY);
    ulib_gscene_query(QUERY);
    ulib_mesh_query(QUERY);
    ulib_pass_query(QUERY);
    ulib_text_query(QUERY);

    ulib_video_query(QUERY);
    ulib_assloader_query(QUERY);

    { // File Dialog
        BEGIN_CLASS("OpenFileEvent", "Event");
        DOC_CLASS("(hidden)");

        open_file_event_file_array_offset = MVAR("string[]", "files", false);
        DOC_VAR("String array containing the files the user selected to open");
        END_CLASS(); // OpenFileEvent
    } // File Dialog

    { // GG static functions
        QUERY->begin_class(QUERY, "GG", "Object");
        ADD_EX("basic/gameloop.ck");

        // svars
        static t_CKUINT gg_log_level_trace = LOG_TRACE;
        static t_CKUINT gg_log_level_debug = LOG_DEBUG;
        static t_CKUINT gg_log_level_info  = LOG_INFO;
        static t_CKUINT gg_log_level_warn  = LOG_WARN;
        static t_CKUINT gg_log_level_error = LOG_ERROR;
        static t_CKUINT gg_log_level_fatal = LOG_FATAL;
        SVAR("int", "LogLevel_Trace", &gg_log_level_trace);
        DOC_VAR("(hidden)");
        SVAR("int", "LogLevel_Debug", &gg_log_level_debug);
        DOC_VAR("(hidden)");
        SVAR("int", "LogLevel_Info", &gg_log_level_info);
        DOC_VAR("(hidden)");
        SVAR("int", "LogLevel_Warn", &gg_log_level_warn);
        DOC_VAR("(hidden)");
        SVAR("int", "LogLevel_Error", &gg_log_level_error);
        DOC_VAR("(hidden)");
        SVAR("int", "LogLevel_Fatal", &gg_log_level_fatal);
        DOC_VAR("(hidden)");

        SVAR("int", "LOGLEVEL_TRACE", &gg_log_level_trace);
        SVAR("int", "LOGLEVEL_DEBUG", &gg_log_level_debug);
        SVAR("int", "LOGLEVEL_INFO", &gg_log_level_info);
        SVAR("int", "LOGLEVEL_WARN", &gg_log_level_warn);
        SVAR("int", "LOGLEVEL_ERROR", &gg_log_level_error);
        SVAR("int", "LOGLEVEL_FATAL", &gg_log_level_fatal);

        SFUN(chugl_set_log_level, "void", "logLevel");
        ARG("int", "level");
        DOC_FUNC(
          "Set the log level for ChuGL's renderer and graphics thread. "
          "Levels are: GG.LogLevel_Trace, GG.LogLevel_Debug, GG.LogLevel_Info, "
          "GG.LogLevel_Warn, GG.LogLevel_Error, GG.LogLevel_Fatal. "
          "Setting a log level will allow all messages of that level and higher "
          "to be printed to the console. Default is GG.LogLevel_Error.");

        QUERY->add_sfun(QUERY, chugl_next_frame, "NextFrameEvent", "nextFrame");
        QUERY->doc_func(
          QUERY,
          "Registers the calling shred to be notified when the next frame is "
          "finished rendering. When all graphics shreds are finished calling."
          "Note: this function returns an event that MUST be waited on for "
          "correct behavior, i.e. GG.nextFrame() => now;"
          "See the ChuGL tutorial and examples for more information.");

        QUERY->add_sfun(QUERY, chugl_get_scene, SG_CKNames[SG_COMPONENT_SCENE],
                        "scene");

        QUERY->add_sfun(QUERY, chugl_set_scene, SG_CKNames[SG_COMPONENT_SCENE],
                        "scene");

        QUERY->add_arg(QUERY, SG_CKNames[SG_COMPONENT_SCENE], "scene");

        // QUERY->add_sfun(QUERY, chugl_gc, "void", "gc");
        // QUERY->doc_func(QUERY, "Trigger garbage collection");

        SFUN(chugl_get_fps, "float", "fps");
        DOC_FUNC("FPS of current window, updated every second");

        SFUN(chugl_set_fps, "void", "fps");
        ARG("int", "fps");
        DOC_FUNC(
          "Hard-limit the frame rate of the graphics thread. By default this is 60. "
          "Lowering this value may improve audio performance in chuck, as graphics "
          "shreds will run less frequently, giving the chuck VM more time to compute "
          "audio samples. Set to a negative value or 0 to disable frame rate limiting "
          "and let graphics run as fast as possible (up to the refresh rate of the "
          "monitor)");

        // note: we use window time here instead of ckdt_sec or system_dt_sec
        // (which are laptimes calculated on the audio thread every cycle of
        // nextFrameWaitingOn ) because the latter values are highly unstable, and do
        // not correspond to the actual average FPS of the graphics window. dt is most
        // likely used for graphical animations, and so therefore should be set by the
        // actual render thread, not the audio thread.
        SFUN(chugl_get_dt, "float", "dt");
        DOC_FUNC("return the laptime of the graphics thread's last frame in seconds");

        SFUN(chugl_get_frame_count, "int", "fc");
        DOC_FUNC("return the number of frames rendered since the start of the program");

        SFUN(chugl_get_root_pass, SG_CKNames[SG_COMPONENT_PASS], "rootPass");
        DOC_FUNC("Get the root pass of the current scene");

        SFUN(chugl_get_default_scene_pass, "ScenePass", "scenePass");
        DOC_FUNC("Get the default render pass (renders the main scene)");

        SFUN(chugl_get_default_scene_pass, "ScenePass", "renderPass");
        DOC_FUNC("Identical to GG.scenePass(). Kept for backwards compat");

        SFUN(chugl_get_default_output_pass, "OutputPass", "outputPass");
        DOC_FUNC(
          "Get the default output pass (renders the main scene to the screen, "
          "with default tonemapping and exposure settings");

        SFUN(chugl_get_default_bloom_pass, "BloomPass", "bloomPass");
        DOC_FUNC(
          "Get the default bloom pass, which is *not* connected on initialization. To "
          "connect, GG.bloom(true)");

        SFUN(chugl_set_bloom, "void", "bloom");
        ARG("int", "connect");
        DOC_FUNC(
          "This is a convenience method for doing 2 steps:"
          "(1) Connecting the default bloom pass to the rendergraph such that it looks "
          "like: "
          "GG.rootPass() --> GG.scenePass() --> GG.bloomPass() --> GG.outputPass(); "
          "And (2) connecting the input texture of the scenepass to the bloomPass, and "
          "the output texture of the bloomPass to the outputPass."
          "See examples/rendergraph/bloom.ck for how to set up via the rendergraph and "
          "GPass API explicitly.");

        SFUN(chugl_get_auto_update_scenegraph, "int", "autoUpdate");
        DOC_FUNC(
          "Returns true if GGen update() functions are automatically called "
          "on all GGens in each active scene graph every frame. Default is true.");

        SFUN(chugl_set_auto_update_scenegraph, "void", "autoUpdate");
        ARG("int", "autoUpdate");
        DOC_FUNC(
          "Set whether GGen update() functions are automatically called "
          "on all GGens in active scene graphs every frame. Default is true.");

        SFUN(gwindow_fullscreen, "void", "fullscreen");
        DOC_FUNC(
          "Shorthand for GWindow.fullscreen(). Added for backwards compatibility");

        SFUN(gwindow_windowed, "void", "windowed");
        ARG("int", "width");
        ARG("int", "height");
        DOC_FUNC("Shorthand for GWindow.windowed(). Added for backwards compatibility");

        SFUN(gwindow_windowed_prev_size, "void", "windowed");
        DOC_FUNC("Shorthand for GWindow.windowed(). Added for backwards compatibility");

        SFUN(chugl_get_default_camera, SG_CKNames[SG_COMPONENT_CAMERA], "camera");
        DOC_FUNC(
          "Shorthand for getting the default Camera that is created upon "
          "startup");

        SFUN(gwindow_set_title, "void", "windowTitle");
        ARG("string", "title");
        DOC_FUNC("Shorthand for GWindow.title(). Added for backwards compatibility");

        SFUN(chugl_get_window_width, "float", "windowWidth");
        DOC_FUNC(
          "Get the width of the current window. Shorthand for GWindow.size().x, added "
          "for backwards compatibility");

        SFUN(chugl_get_window_height, "float", "windowHeight");
        DOC_FUNC(
          "Get the height of the current window. Shorthand for GWindow.size().y, added "
          "for backwards compatibility");

        SFUN(chugl_get_mouse_x, "float", "mouseX");
        DOC_FUNC("Get the x position of the mouse cursor in screen coordinates");

        SFUN(chugl_get_mouse_y, "float", "mouseY");
        DOC_FUNC("Get the y position of the mouse cursor in screen coordinates");

        SFUN(chugl_get_frame_width, "float", "frameWidth");
        DOC_FUNC(
          "Get the width of the current window's framebuffer in pixels. Shorthand for "
          "GWindow.framebufferSize().x, added for backwards compatibility");

        SFUN(chugl_get_frame_height, "float", "frameHeight");
        DOC_FUNC(
          "Get the height of the current window's framebuffer in pixels. Shorthand for "
          "GWindow.framebufferSize().y, added for backwards compatibility");

        SFUN(chugl_unregister_shred, "void", "unregisterShred");
        DOC_FUNC(
          "Unregisters the calling shred from ChuGL so that it is no longer marked as "
          "a graphics shred. Do this if you want a shred to exit a GG.nextFrame() => "
          "now gameloop and move on to other tasks. Otherwise, the window will hang "
          "as it waits for this shred to call GG.nextFrame() again.");

        SFUN(chugl_open_file_dialog, "string", "openFileDialog");
        ARG("string", "default_path_or_file");
        DOC_FUNC(
          "(hidden) "
          "Opens an open-file file dialog for the user to select a file. Returns "
          "null if the user cancels the dialog without selecting a file."
          "NOTE: this version of the method is *synchronous* and *blocking*, "
          "meaning that while the user is on the dialog, chuck VM execution--along "
          "with audio synthesis--will be paused!"
          "param `default_path_or_file` sets default directory and/or save file name "
          "in the modal. End this param with a '/' to set only the directory. If "
          "null, defaults me.dir()");

        SFUN(chugl_open_file_dialog_async, "OpenFileEvent", "openFileDialogAsync");
        DOC_FUNC("(hidden)");

        // SFUN(chugl_save_file_dialog, "string", "saveFileDialog");
        // DOC_FUNC(
        //   "Open a system save file dialog for the user to select a save path. Returns
        //   " "null if the user cancels the dialog without selecting a path." "NOTE:
        //   this version of the method is *synchronous* and *blocking*, " "meaning that
        //   while the user is on the dialog, chuck VM execution--along " "with audio
        //   synthesis--will be paused!");

        SFUN(chugl_save_file_dialog_ex, "string", "saveFileDialog");
        ARG("string", "default_path_or_file");
        DOC_FUNC(
          "(hidden) "
          "Open a system save file dialog for the user to select a save path. Returns "
          "null if the user cancels the dialog without selecting a path."
          "NOTE: this version of the method is *synchronous* and *blocking*, "
          "meaning that while the user is on the dialog, chuck VM execution--along "
          "with audio synthesis--will be paused!"
          "param `default_path_or_file` sets default directory and/or save file name "
          "in the modal. End this param with a '/' to set only the directory. If "
          "null, defaults me.dir()");

        SFUN(chugl_select_folder_dialog, "string", "selectFolderDialog");
        ARG("string", "default_path_or_file");
        DOC_FUNC(
          "(hidden) "
          "Open a file dialog for the user to select a folder. Returns "
          "null if the user cancels the dialog without selecting a folder."
          "NOTE: this version of the method is *synchronous* and *blocking*, "
          "meaning that while the user is on the dialog, chuck VM execution--along "
          "with audio synthesis--will be paused!"
          "param `default_path` sets directory that the dialog opens "
          "to. if null, defaults to me.dir().");

        SFUN(chugl_check_vtable_offset, "int", "offset");
        ARG("Object", "obj");
        ARG("string", "field");
        DOC_FUNC("(hidden)");

        SFUN(chugl_reset_to_default, "void", "reset");
        DOC_FUNC("reset the scenegraph to the default startup state.");

        SFUN(chugl_stats, "ChuGL_Stats", "stats");
        DOC_FUNC("get stats on memory usage / etc about chugl since startup.");

        END_CLASS();
    } // GG

    { // chugin listeners

        // shred destroy listener
        QUERY->register_shreds_watcher(QUERY, chugl_shred_on_destroy_listener,
                                       ckvm_shreds_watch_REMOVE, NULL);
    }

    { // Default rendergraph
        // passRoot()
        SG_Pass* root_pass     = ulib_pass_create(SG_PassType_Root, NULL, true, NULL);
        gg_config.root_pass_id = root_pass->id;

        // renderPass for main scene
        SG_Pass* render_pass = ulib_pass_create(SG_PassType_Scene, NULL, true, NULL);
        gg_config.default_scene_pass_id = render_pass->id;

        // output pass
        Chuck_Object* output_pass_ckobj = chugin_createCkObj("OutputPass", true);
        SG_Pass* output_pass
          = ulib_pass_create_output_pass(NULL, output_pass_ckobj, true, NULL);
        gg_config.default_output_pass_id = output_pass->id;

        SG_Pass* bloom_pass = ulib_pass_create(SG_PassType_Bloom, NULL, true, NULL);
        gg_config.default_bloom_pass_id = bloom_pass->id;
    }

    { // default config
        CQ_PushCommand_SetChuckVMInfo(g_chuglAPI->vm->srate(g_chuglVM));
    }

    chugl_init_default_setup_impl();

    // init chuck events (nextFrame, windowResize etc)
    Event_Init(g_chuglAPI, g_chuglVM);

    // wasn't that a breeze?
    return true;
}
