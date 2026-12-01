#include <jni.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

namespace {
constexpr float PI = 3.14159265358979323846f;
constexpr int BG = 0xFF05080F, PANEL = 0xFF0A1226, BORDER = 0xFF1E293B;
constexpr int CYAN = 0xFF52F7FF, PURPLE = 0xFFA78BFA, PINK = 0xFFEC4899;
constexpr int WHITE = 0xFFE0F2FE, MUTED = 0xFF94A3B8, GOLD = 0xFFFFD166;
int screen = 0, language = 0;
bool languageChosen = false;
float vw = 360, vh = 800, density = 1;
std::chrono::steady_clock::time_point started;
jclass canvasClass, paintClass, typefaceClass;
jmethodID drawColor, drawCircle, drawRoundRect, drawText, drawLine;
jmethodID paintCtor, setColor, setStyle, setStrokeWidth, setTextSize, setTextAlign, setAntiAlias, setTypeface;
jmethodID typefaceCreate;
jobject paint;
jobject strokeStyle, fillStyle, centerAlign;
bool ready = false;

const char* langCodes[] = {"ar","en","es","zh","ja","fr","pt","ru","de","id","hi","tr"};
const char* langNames[] = {"العربية","English","Español","中文","日本語","Français","Português","Русский","Deutsch","Indonesia","हिन्दी","Türkçe"};
const char* langFlags[] = {"DZ","GB","ES","CN","JP","FR","PT","RU","DE","ID","IN","TR"};
const char* endless[] = {"الوضع اللانهائي","Endless Mode","Modo Infinito","无尽模式","無限モード","Mode Infini","Modo Infinito","Бесконечный режим","Endlosmodus","Mode Tanpa Akhir","अनंत मोड","Sonsuz Mod"};
const char* story[] = {"طور القصة","Story Mode","Modo Historia","故事模式","ストーリーモード","Mode Histoire","Modo História","Сюжетный режим","Story-Modus","Mode Cerita","कहानी मोड","Hikâye Modu"};
const char* daily[] = {"التحديات اليومية","Daily Challenges","Desafíos diarios","每日挑战","デイリーチャレンジ","Défis quotidiens","Desafios diários","Ежедневные испытания","Tägliche Herausforderungen","Tantangan Harian","दैनिक चुनौतियाँ","Günlük Görevler"};
const char* shop[] = {"المتجر","Shop","Tienda","商店","ショップ","Boutique","Loja","Магазин","Shop","Toko","दुकान","Mağaza"};
const char* settings[] = {"الإعدادات","Settings","Ajustes","设置","設定","Paramètres","Configurações","Настройки","Einstellungen","Pengaturan","सेटिंग्स","Ayarlar"};
const char* confirm[] = {"متابعة","Continue","Continuar","继续","続ける","Continuer","Continuar","Продолжить","Weiter","Lanjutkan","जारी रखें","Devam"};
const char* langSub[] = {"يمكنك تغيير اللغة لاحقاً من الإعدادات","You can change this later in Settings","Puedes cambiarlo más tarde en Ajustes","之后可在设置中更改","後で設定から変更できます","Vous pourrez modifier ce choix dans les paramètres","Você pode alterar depois nas Configurações","Позже это можно изменить в настройках","Du kannst dies später in den Einstellungen ändern","Anda dapat mengubahnya nanti di Pengaturan","आप इसे बाद में सेटिंग में बदल सकते हैं","Bunu daha sonra Ayarlar'dan değiştirebilirsiniz"};
const char* arena[] = {"ARENA ROGUELITE","ARENA ROGUELITE","ARENA ROGUELITE","竞技场 Roguelite","アリーナ ローグライト","ARENA ROGUELITE","ARENA ROGUELITE","АРЕНА ROGUELITE","ARENA ROGUELITE","ARENA ROGUELITE","एरीना रोगलाइट","ARENA ROGUELITE"};

void init(JNIEnv* e) {
    if (ready) return;
    canvasClass = (jclass)e->NewGlobalRef(e->FindClass("android/graphics/Canvas"));
    paintClass = (jclass)e->NewGlobalRef(e->FindClass("android/graphics/Paint"));
    typefaceClass = (jclass)e->NewGlobalRef(e->FindClass("android/graphics/Typeface"));
    drawColor = e->GetMethodID(canvasClass,"drawColor","(I)V");
    drawCircle = e->GetMethodID(canvasClass,"drawCircle","(FFFLandroid/graphics/Paint;)V");
    drawRoundRect = e->GetMethodID(canvasClass,"drawRoundRect","(FFFFFFLandroid/graphics/Paint;)V");
    drawText = e->GetMethodID(canvasClass,"drawText","(Ljava/lang/String;FFLandroid/graphics/Paint;)V");
    drawLine = e->GetMethodID(canvasClass,"drawLine","(FFFFLandroid/graphics/Paint;)V");
    paintCtor = e->GetMethodID(paintClass,"<init>","(I)V");
    setColor = e->GetMethodID(paintClass,"setColor","(I)V");
    setStyle = e->GetMethodID(paintClass,"setStyle","(Landroid/graphics/Paint$Style;)V");
    setStrokeWidth = e->GetMethodID(paintClass,"setStrokeWidth","(F)V");
    setTextSize = e->GetMethodID(paintClass,"setTextSize","(F)V");
    setTextAlign = e->GetMethodID(paintClass,"setTextAlign","(Landroid/graphics/Paint$Align;)V");
    setAntiAlias = e->GetMethodID(paintClass,"setAntiAlias","(Z)V");
    setTypeface = e->GetMethodID(paintClass,"setTypeface","(Landroid/graphics/Typeface;)Landroid/graphics/Typeface;");
    typefaceCreate = e->GetStaticMethodID(typefaceClass,"create","(Ljava/lang/String;I)Landroid/graphics/Typeface;");
    jclass style = e->FindClass("android/graphics/Paint$Style");
    jfieldID stroke = e->GetStaticFieldID(style,"STROKE","Landroid/graphics/Paint$Style;");
    jfieldID fill = e->GetStaticFieldID(style,"FILL","Landroid/graphics/Paint$Style;");
    strokeStyle = e->NewGlobalRef(e->GetStaticObjectField(style,stroke));
    fillStyle = e->NewGlobalRef(e->GetStaticObjectField(style,fill));
    jclass align = e->FindClass("android/graphics/Paint$Align");
    jfieldID center = e->GetStaticFieldID(align,"CENTER","Landroid/graphics/Paint$Align;");
    centerAlign = e->NewGlobalRef(e->GetStaticObjectField(align,center));
    paint = e->NewGlobalRef(e->NewObject(paintClass,paintCtor,1));
    e->CallVoidMethod(paint,setAntiAlias,JNI_TRUE);
    jstring family = e->NewStringUTF("sans-serif");
    jobject tf = e->CallStaticObjectMethod(typefaceClass,typefaceCreate,family,1);
    e->CallObjectMethod(paint,setTypeface,tf);
    e->DeleteLocalRef(tf);
    e->DeleteLocalRef(family);
    e->DeleteLocalRef(style);
    e->DeleteLocalRef(align);
    ready = !e->ExceptionCheck();
}
void color(JNIEnv* e,int c){e->CallVoidMethod(paint,setColor,c);}
void style(JNIEnv* e,jobject s){e->CallVoidMethod(paint,setStyle,s);}
void stroke(JNIEnv* e,float w){e->CallVoidMethod(paint,setStrokeWidth,w);}
void circle(JNIEnv* e,jobject c,float x,float y,float r,int col,float sw=0){
    color(e,col); style(e,sw>0?strokeStyle:fillStyle); if(sw>0)stroke(e,sw);
    e->CallVoidMethod(c,drawCircle,x,y,r,paint);
}
void rect(JNIEnv* e,jobject c,float x,float y,float w,float h,float radius,int col,int outline=0){
    color(e,outline?outline:col); style(e,outline?strokeStyle:fillStyle); if(outline)stroke(e,1.2f);
    e->CallVoidMethod(c,drawRoundRect,x,y,x+w,y+h,radius,radius,paint);
}
void line(JNIEnv* e,jobject c,float x1,float y1,float x2,float y2,int col,float sw){
    color(e,col);style(e,strokeStyle);stroke(e,sw);e->CallVoidMethod(c,drawLine,x1,y1,x2,y2,paint);
}
void txt(JNIEnv* e,jobject c,const char* s,float x,float y,float size,int col,bool bold=false){
    color(e,col);style(e,fillStyle);e->CallVoidMethod(paint,setTextSize,size);
    jstring family=e->NewStringUTF(bold?"sans-serif-black":"sans-serif");
    jobject tf=e->CallStaticObjectMethod(typefaceClass,typefaceCreate,family,bold?1:0);
    e->CallObjectMethod(paint,setTypeface,tf);e->DeleteLocalRef(tf);e->DeleteLocalRef(family);
    e->CallVoidMethod(paint,setTextAlign,centerAlign);
    jstring str=e->NewStringUTF(s);e->CallVoidMethod(c,drawText,str,x,y,paint);e->DeleteLocalRef(str);
}
void logo(JNIEnv* e,jobject c,float cx,float cy,float size,float t){
    float r=size*.46f;
    circle(e,c,cx,cy,r,0xFF0A1226,0);
    circle(e,c,cx,cy,r,0x6652F7FF,1.0f);
    circle(e,c,cx,cy,r*.72f,0xFF52F7FF,1.8f);
    circle(e,c,cx,cy,r*.72f,0xFF05080F,0);
    circle(e,c,cx,cy,r*.57f,0x6652F7FF,1.0f);
    for(int i=0;i<42;i++){
        float a=2*PI*i/42+t*.12f;
        circle(e,c,cx+std::cos(a)*r,cy+std::sin(a)*r,1.2f,0x8852F7FF);
    }
    for(int i=0;i<13;i++){
        float a=-PI/2+i*.095f+t*.9f;
        line(e,c,cx+std::cos(a)*r*.84f,cy+std::sin(a)*r*.84f,
             cx+std::cos(a+.065f)*r*.84f,cy+std::sin(a+.065f)*r*.84f,CYAN,2.3f);
    }
    for(int i=0;i<10;i++){
        float a=PI/3+i*.10f-t*.7f;
        line(e,c,cx+std::cos(a)*r*.84f,cy+std::sin(a)*r*.84f,
             cx+std::cos(a+.065f)*r*.84f,cy+std::sin(a+.065f)*r*.84f,PINK,2.1f);
    }
    // Stylized lightning bolt, composed of native line segments.
    line(e,c,cx+3,cy-r*.28f,cx-10,cy+2,CYAN,4);
    line(e,c,cx-10,cy+2,cx+1,cy+2,CYAN,4);
    line(e,c,cx+1,cy+2,cx-3,cy+r*.30f,CYAN,4);
}
void background(JNIEnv* e,jobject c,float t){
    e->CallVoidMethod(c,drawColor,BG);
    for(int i=0;i<36;i++){
        float x=std::fmod((i*73.0f+11),vw);
        float y=std::fmod((i*131.0f+29),vh);
        float pulse=.35f+.65f*(.5f+.5f*std::sin(t*1.2f+i));
        circle(e,c,x,y,1.0f+pulse*.7f,0xFF17394B);
    }
    circle(e,c,vw*.5f,vh*.42f,std::min(vw,vh)*.46f,0x1452F7FF,2);
}
void drawLoading(JNIEnv* e,jobject c,float t){
    background(e,c,t);
    float cx=vw*.5f,cy=vh*.39f+std::sin(t*1.5f)*4;
    logo(e,c,cx,cy,108,t);
    txt(e,c,"NEON",cx-53,cy+87,43,CYAN,true);
    txt(e,c,"RIFT",cx+53,cy+87,43,PURPLE,true);
    line(e,c,cx-75,cy+110,cx-28,cy+110,0x7752F7FF,1);
    txt(e,c,arena[language],cx,cy+114,9,0xFFB8C7D9,true);
    line(e,c,cx+28,cy+110,cx+75,cy+110,0x7752F7FF,1);
    float p=std::clamp(t/2.8f,0.0f,1.0f);
    txt(e,c,(std::to_string((int)(p*100))+"%").c_str(),cx,cy+205,13,WHITE,true);
    rect(e,c,cx-100,cy+220,200,4,4,0xFF182033);
    rect(e,c,cx-100,cy+220,200*p,4,4,CYAN);
    txt(e,c,"v3.5",cx,vh-30,11,0xFF64748B);
    if(p>=1.0f) screen=languageChosen?2:1;
}
void drawLanguage(JNIEnv* e,jobject c,float t){
    background(e,c,t);
    float cx=vw*.5f;
    float iconY=std::max(76.0f,vh*.115f);
    logo(e,c,cx,iconY,96,t);
    txt(e,c,"SELECT",cx-60,iconY+78,28,CYAN,true);
    txt(e,c,"LANGUAGE",cx+65,iconY+78,28,PURPLE,true);
    txt(e,c,langSub[language],cx,std::min(vh*.29f,iconY+112),12,0xFFB8C7D9);
    float top=std::min(vh*.34f,iconY+142);
    float bottom=vh-86;
    float rowH=std::min(49.0f,(bottom-top)/6.0f);
    float gap=7.0f;
    float cellW=std::min(208.0f,(vw-38.0f)/2.0f);
    float startX=(vw-(cellW*2+gap))/2;
    for(int i=0;i<12;i++){
        int col=i%2,row=i/2;
        float x=startX+col*(cellW+gap),y=top+row*(rowH+gap);
        int edge=i==language?CYAN:BORDER;
        rect(e,c,x,y,cellW,rowH,11,PANEL,edge);
        txt(e,c,langFlags[i],x+27,y+rowH*.63f,18,WHITE);
        txt(e,c,langNames[i],x+cellW*.60f,y+rowH*.63f,13,i==language?CYAN:WHITE,true);
        if(i==language)circle(e,c,x+cellW-13,y+rowH*.5f,3.5f,CYAN);
    }
    float bw=std::min(vw-42.0f,cellW*2+gap);
    rect(e,c,(vw-bw)/2,vh-67,bw,48,13,0xFF153144,CYAN);
    txt(e,c,confirm[language],cx,vh-37,16,CYAN,true);
}
void drawMenu(JNIEnv* e,jobject c,float t){
    background(e,c,t);
    float cx=vw*.5f;
    float scale=std::min(1.0f,(vh-24.0f)/760.0f);
    float y=std::max(66.0f,70.0f+(vh-760.0f)*.06f);
    logo(e,c,cx,y,84,t);
    txt(e,c,"NEON",cx-47,y+68,34,CYAN,true);
    txt(e,c,"RIFT",cx+48,y+68,34,PURPLE,true);
    txt(e,c,arena[language],cx,y+91,9,0xFFB8C7D9,true);

    float maxW=std::min(vw-30.0f,420.0f),left=(vw-maxW)/2;
    // Original menu top strip: best-wave stat, information action and shard balance.
    float topY=y+111;
    rect(e,c,left,topY,maxW,40,11,PANEL,BORDER);
    txt(e,c,"★  1",left+43,topY+26,13,GOLD,true);
    txt(e,c,"ⓘ",cx,topY+26,18,CYAN,true);
    txt(e,c,"0  ◆",left+maxW-43,topY+26,13,PURPLE,true);

    float bh=49*scale,gap=8*scale,by=topY+49;
    const char* hero[]={endless[language],story[language],daily[language]};
    int colors[]={CYAN,PURPLE,GOLD};
    for(int i=0;i<3;i++){
        float yy=by+i*(bh+gap);
        rect(e,c,left,yy,maxW,bh,14,PANEL,BORDER);
        rect(e,c,left,yy,3,bh,2,colors[i]);
        txt(e,c,i==0?"∞":(i==1?"▤":"◷"),left+31,yy+bh*.64f,22,colors[i],true);
        txt(e,c,hero[i],cx+12,yy+bh*.63f,14,WHITE,true);
        txt(e,c,"›",left+maxW-25,yy+bh*.65f,25,colors[i],true);
    }
    float diffY=by+3*(bh+gap)+1;
    rect(e,c,left+maxW*.25f,diffY,maxW*.5f,30,10,0xFF101A30,0xFF38445D);
    txt(e,c,"NORMAL  •  DIFFICULTY",cx,diffY+20,10,MUTED,true);

    float tileY=diffY+39,tw=(maxW-9)/2,th=43*scale,tileGap=8*scale;
    const char* tileIcons[]={"◇","⚙","✦","★"};
    const char* tileLabels[]={shop[language],settings[language],"Daily Rewards","Achievements"};
    int tileColors[]={GOLD,CYAN,PURPLE,GOLD};
    for(int i=0;i<4;i++){
        int col=i%2,row=i/2;
        float x=left+col*(tw+9),yy=tileY+row*(th+tileGap);
        rect(e,c,x,yy,tw,th,12,PANEL,BORDER);
        txt(e,c,tileIcons[i],x+22,yy+th*.64f,16,tileColors[i],true);
        txt(e,c,tileLabels[i],x+tw*.57f,yy+th*.64f,11,WHITE,true);
    }
    float exitY=tileY+2*(th+tileGap)+2;
    rect(e,c,left,exitY,maxW,34,10,0xFF12060A,0xFF4A1E2B);
    txt(e,c,"↪  EXIT GAME",cx,exitY+22,11,0xFFFF4D6D,true);
    txt(e,c,"NEON RIFT  •  v3.5",cx,std::min(vh-12.0f,exitY+51),9,0xFF64748B);
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeFrontendView_nativeInit(JNIEnv* e,jobject,jboolean chosen,jint lang){
    init(e); languageChosen=chosen;language=std::clamp((int)lang,0,11);
    screen=0;started=std::chrono::steady_clock::now();
}
extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeFrontendView_nativeDraw(JNIEnv* e,jobject,jobject canvas,jint width,jint height,jfloat d){
    init(e);density=std::max(.5f,(float)d);vw=width/density;vh=height/density;
    float t=std::chrono::duration<float>(std::chrono::steady_clock::now()-started).count();
    e->CallVoidMethod(canvas,drawColor,BG);
    if(screen==0)drawLoading(e,canvas,t);
    else if(screen==1)drawLanguage(e,canvas,t);
    else if(screen==2)drawMenu(e,canvas,t);
}
extern "C" JNIEXPORT jint JNICALL
Java_com_oussama_neonrift_NativeFrontendView_nativeTouch(JNIEnv*,jobject,jfloat px,jfloat py){
    float x=px/std::max(.5f,density),y=py/std::max(.5f,density);
    if(screen==1){
        float iconY=std::max(76.0f,vh*.115f),top=std::min(vh*.34f,iconY+142),bottom=vh-86;
        float rowH=std::min(49.0f,(bottom-top)/6.0f),gap=7,cellW=std::min(208.0f,(vw-38.0f)/2.0f);
        float startX=(vw-(cellW*2+gap))/2;
        if(y>=top&&y<top+6*(rowH+gap)){
            int row=std::clamp((int)((y-top)/(rowH+gap)),0,5);
            int col=x<vw*.5f?0:1;
            language=std::clamp(row*2+col,0,11);
            return 0;
        }
        if(y>=vh-80){languageChosen=true;screen=2;return 1;}
    } else if(screen==2){
        float yy=std::max(66.0f,70.0f+(vh-760.0f)*.06f);
        float scale=std::min(1.0f,(vh-24.0f)/760.0f);
        float maxW=std::min(vw-30.0f,420.0f),left=(vw-maxW)/2;
        float topY=yy+111.0f;
        float bh=49.0f*scale,gap=8.0f*scale,by=topY+49.0f;
        if(y>=by&&y<=by+bh&&x>=left&&x<=left+maxW)return 2; // Endless
        float diffY=by+3*(bh+gap)+1;
        float tileY=diffY+39.0f,tw=(maxW-9.0f)/2.0f,th=43.0f*scale,tileGap=8.0f*scale;
        float tileRow2=tileY+th+tileGap;
        if(y>=tileY&&y<=tileRow2+th&&x>=left+tw+9.0f&&x<=left+maxW){
            // Settings tile opens the native language picker until the full settings panel is ported.
            screen=1;return 0;
        }
        float exitY=tileY+2*(th+tileGap)+2;
        if(y>=exitY&&y<=exitY+34.0f)return 3;
    }
    return 0;
}
extern "C" JNIEXPORT jint JNICALL
Java_com_oussama_neonrift_NativeFrontendView_nativeGetLanguage(JNIEnv*,jobject){return language;}
