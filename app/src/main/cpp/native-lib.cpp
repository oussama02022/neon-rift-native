// JNI bridge only. Game logic lives in game/Game.*, drawing in game/Renderer.*.
#include <GLES3/gl3.h>
#include <android/log.h>
#include <jni.h>

#include <chrono>
#include <mutex>

#include "game/Fx.h"
#include "game/Game.h"
#include "game/Renderer.h"
#include "game/Settings.h"

namespace {
constexpr const char* TAG = "NeonRiftNative";
neon::Game g_game;
neon::Renderer g_renderer;
neon::Fx g_fx;
neon::Settings g_settings;
bool g_settingsOpen = false;
std::mutex g_mu;  // game state is touched by the GL thread and (stats/upgrade calls) the UI thread
std::chrono::steady_clock::time_point g_last;
}  // namespace


extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeOpenSettings(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_settingsOpen = true;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeCloseSettings(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_settingsOpen = false;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_renderer.init()) __android_log_print(ANDROID_LOG_ERROR, TAG, "renderer init failed");
    g_game.start();
    g_fx.reset(g_game);
    g_last = std::chrono::steady_clock::now();
    __android_log_print(ANDROID_LOG_INFO, TAG, "Native game core ready");
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetAtlas(JNIEnv*, jobject, jint tex) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.setAtlas((GLuint)tex);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*, jobject, jint w, jint h, jfloat density) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.resize(w, h, density);
    glViewport(0, 0, g_game.width, g_game.height);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*, jobject, jfloat x, jfloat y, jint action) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_settingsOpen) { g_game.touch(x, y, action); return; }
    if (action != 2) return;
    const float scale = std::max(.01f, std::min(g_game.width / 360.0f, g_game.height / 640.0f));
    const float sx=x/scale, sy=y/scale, logicalW=g_game.width/scale;
    const float panelW=std::min(logicalW-24.0f,520.0f), left=(logicalW-panelW)*.5f;
    if(sy<52.0f && sx<left+76.0f){g_settingsOpen=false;return;}
    if(sy>=66.0f && sy<=108.0f){
        const float tw=(panelW-39.0f)/4.0f;
        g_settings.tab=(neon::SettingsTab)std::clamp((int)((sx-left-12.0f)/(tw+5.0f)),0,3);return;
    }
    int count=0;
    for(const auto& d:neon::settings_ui::kControls) if((int)d.tab==(int)g_settings.tab) ++count;
    if(g_settings.tab==neon::SettingsTab::General) count+=3;
    const float rowTop=120.0f;
    const float rowGap=8.0f;
    const float rowH=std::min(58.0f,(g_game.height/scale-rowTop-12.0f-rowGap*std::max(0,count-1))/std::max(1,count));
    const float valueRatio=std::clamp((sx-left-26.0f)/std::max(1.0f,panelW-52.0f),0.0f,1.0f);
    int index=0;
    for(const auto& d:neon::settings_ui::kControls){
        if((int)d.tab!=(int)g_settings.tab)continue;
        const float rowY=rowTop+index*(rowH+rowGap);
        if(sy>=rowY&&sy<=rowY+rowH){
            switch(d.group){
                case neon::settings_ui::Group::SoundMain: if(std::string(d.id)=="soundToggle")g_settings.audioOn=!g_settings.audioOn;else g_settings.musicOn=!g_settings.musicOn;break;
                case neon::settings_ui::Group::MusicStyle:g_settings.musicStyle=(neon::MusicStyle)(((int)g_settings.musicStyle+1)%3);break;
                case neon::settings_ui::Group::MusicVolume:g_settings.musicVolume=std::clamp((int)(valueRatio*20.0f+0.5f)*5,0,100);break;
                case neon::settings_ui::Group::EffectsVolume:g_settings.sfxVolume=std::clamp((int)(valueRatio*20.0f+0.5f)*5,0,100);break;
                case neon::settings_ui::Group::GraphicsResolution:g_settings.gfxResolutionSlider=std::clamp((int)(valueRatio*20.0f+0.5f)*5,0,100);break;
                case neon::settings_ui::Group::FrameRate:g_settings.fpsCap30=!g_settings.fpsCap30;break;
                case neon::settings_ui::Group::AutoQuality:g_settings.autoQuality=!g_settings.autoQuality;break;
                case neon::settings_ui::Group::ControlMode:g_settings.controlMode=(neon::ControlMode)(((int)g_settings.controlMode+1)%3);break;
                case neon::settings_ui::Group::JoystickPosition:g_settings.joystickPosition=g_settings.joystickPosition==neon::JoystickPosition::Left?neon::JoystickPosition::Right:neon::JoystickPosition::Left;break;
                case neon::settings_ui::Group::DirectSensitivity:g_settings.directSensitivity=50+(int)(valueRatio*45.0f+0.5f)*10;break;
                case neon::settings_ui::Group::ButtonOpacity:g_settings.buttonsOpacity=20+(int)(valueRatio*16.0f+0.5f)*5;break;
                case neon::settings_ui::Group::ButtonSize:g_settings.buttonsSize=60+(int)(valueRatio*18.0f+0.5f)*5;break;
                case neon::settings_ui::Group::Language:{
                    static const char* codes[]={"ar","en","es","zh","ja","fr","pt","ru","de","id","hi","tr"};
                    auto it=std::find(std::begin(codes),std::end(codes),g_settings.language);
                    const int current=it==std::end(codes)?0:(int)(it-std::begin(codes));
                    g_settings.language=codes[(current+1)%12];
                    break;
                }
                case neon::settings_ui::Group::Difficulty:g_settings.difficulty=(neon::Difficulty)(((int)g_settings.difficulty+1)%3);break;
                case neon::settings_ui::Group::Vibration:g_settings.vibration=!g_settings.vibration;break;
                case neon::settings_ui::Group::AutoDash:g_settings.autoDash=!g_settings.autoDash;break;
                case neon::settings_ui::Group::AutoPause:g_settings.autoPause.enabled=!g_settings.autoPause.enabled;break;
                default:break;
            }return;
        }
        ++index;
    }
    if(g_settings.tab==neon::SettingsTab::General){
        const bool* unused=nullptr; (void)unused;
        const bool inSubRow=sy>=rowTop+index*(rowH+rowGap);
        if(inSubRow){
            const int sub=std::clamp((int)((sy-(rowTop+index*(rowH+rowGap)))/(rowH+rowGap)),0,2);
            if(sub==0)g_settings.autoPause.onBlur=!g_settings.autoPause.onBlur;
            else if(sub==1)g_settings.autoPause.onVisibilityChange=!g_settings.autoPause.onVisibilityChange;
            else g_settings.autoPause.onAudioInterruption=!g_settings.autoPause.onAudioInterruption;
        }
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - g_last).count();
    g_last = now;
    if(!g_settingsOpen){g_game.update(dt);g_fx.update(dt,g_game);}
    g_renderer.render(g_game,g_fx,g_settings,g_settingsOpen);
}

// [level, xp, xpNext, wave, hp, maxHp, levelUpPending, gameOver, kills]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStats(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const float v[9] = {(float)g_game.level, g_game.xp, g_game.xpNext, (float)g_game.wave, g_game.playerHp, g_game.playerMaxHp,
                        g_game.levelUpPending ? 1.0f : 0.0f, g_game.gameOver ? 1.0f : 0.0f, (float)g_game.kills};
    jfloatArray out = env->NewFloatArray(9);
    env->SetFloatArrayRegion(out, 0, 9, v);
    return out;
}

// Pairs of (upgradeId, currentLevel) for each offered card; empty when no level-up is pending.
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeChoices(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const int n = g_game.levelUpPending ? g_game.choiceCount : 0;
    jintArray out = env->NewIntArray(n * 2);
    for (int i = 0; i < n; i++) {
        const jint pair[2] = {g_game.choices[i], g_game.upLevel[g_game.choices[i]]};
        env->SetIntArrayRegion(out, i * 2, 2, pair);
    }
    return out;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativePick(JNIEnv*, jobject, jint slot) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.pickUpgrade(slot);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRestart(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.start();
    g_fx.reset(g_game);
}

// Sound-effect bits accumulated since the last call (see Fx::sfx); also reports whether a boss is alive.
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSfx(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const unsigned b = g_fx.sfx;
    g_fx.sfx = 0;
    return (jint)(b | (g_game.boss.active ? 256u : 0u));
}
