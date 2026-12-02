package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.max
import kotlin.math.min

/** Native recreation of the original four-tab settings panel. Values are persisted under the original DOM IDs. */
class NativeSettingsView(
    context: Context,
    private val language: String,
    private val onBack: () -> Unit
) : View(context) {
    private val prefs = context.getSharedPreferences("neon_rift", Context.MODE_PRIVATE)
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val cyan = Color.rgb(82,247,255)
    private val purple = Color.rgb(167,139,250)
    private val panel = Color.rgb(12,22,43)
    private val line = Color.rgb(43,66,91)
    private var tab = 0
    private var scroll = 0f
    private var downY = 0f
    private var downX = 0f
    private var moved = false
    private var contentBottom = 0f
    private val tabs = listOf("الصوت","الرسومات","التحكم","عام")
    private val tabsEn = listOf("SOUND","GRAPHICS","CONTROLS","GENERAL")
    private val languages = listOf("ar","en","es","zh","ja","fr","pt","ru","de","id","hi","tr")
    private val names = mapOf(
        "sound" to "الصوت", "music" to "الموسيقى", "musicStyle" to "نمط الموسيقى",
        "musicVolume" to "مستوى الموسيقى", "sfxVolume" to "المؤثرات الصوتية",
        "gfxResolution" to "دقة العرض", "fpsCap" to "حد الإطارات 30 FPS", "autoQuality" to "الجودة التلقائية",
        "controlType_title" to "طريقة التحكم", "joyPos_title" to "موضع عصا التحكم",
        "directSensitivity" to "حساسية اللمس", "buttonsOpacity" to "شفافية الأزرار",
        "buttonsSize" to "حجم الأزرار", "hudEdit_btn" to "تعديل HUD",
        "language" to "اللغة", "difficulty" to "الصعوبة", "vibration" to "الاهتزاز",
        "dash_title" to "اندفاع تلقائي", "autoPause_title" to "إيقاف تلقائي عند الخروج",
        "autoPause_blur" to "عند فقدان التركيز", "autoPause_visibility" to "عند إخفاء التطبيق",
        "autoPause_audio" to "عند انقطاع الصوت"
    )
    private val namesEn = mapOf(
        "sound" to "Sound", "music" to "Music", "musicStyle" to "Music style",
        "musicVolume" to "Music volume", "sfxVolume" to "Sound effects",
        "gfxResolution" to "Render resolution", "fpsCap" to "30 FPS limit", "autoQuality" to "Auto quality",
        "controlType_title" to "Control type", "joyPos_title" to "Joystick position",
        "directSensitivity" to "Touch sensitivity", "buttonsOpacity" to "Button opacity",
        "buttonsSize" to "Button size", "hudEdit_btn" to "Edit HUD",
        "language" to "Language", "difficulty" to "Difficulty", "vibration" to "Vibration",
        "dash_title" to "Auto dash", "autoPause_title" to "Pause when backgrounded",
        "autoPause_blur" to "On focus loss", "autoPause_visibility" to "When app is hidden",
        "autoPause_audio" to "On audio interruption"
    )
    private data class Item(val key:String, val type:Int, val min:Int=0, val max:Int=1, val step:Int=1, val choices:List<String> = emptyList())
    private val rows = listOf(
        listOf(Item("soundToggle",0),Item("musicToggle",0),Item("musicStyleSeg",2,choices=listOf("هادئ","كلاسيكي","إيقاعي")),Item("musicVolume",1,0,100,5),Item("sfxVolume",1,0,100,5)),
        listOf(Item("gfxResolution",1,0,100,5),Item("fpsCapToggle",0),Item("autoQualityToggle",0)),
        listOf(Item("controlTypeSelector",2,choices=listOf("عصا ثابتة","لمس مباشر","عصا متحركة")),Item("joystickPosition",2,choices=listOf("يسار","يمين")),Item("directSensitivity",1,50,500,10),Item("buttonsOpacity",1,20,100,5),Item("buttonsSize",1,60,150,5),Item("hudEditBtn",3)),
        listOf(Item("languageBtn",3),Item("diffSeg",2,choices=listOf("عادي","صعب","كابوس")),Item("vibToggle",0),Item("dashAutoToggle",0),Item("autoPauseToggle",0),Item("autoPauseBlur",0),Item("autoPauseVis",0),Item("autoPauseAudio",0))
    )
    private fun title(key:String):String = (if(language=="ar") names else namesEn)[key] ?: key
    private fun default(key:String)=when(key){"soundToggle","musicToggle","autoQualityToggle","vibToggle","autoPauseToggle","autoPauseBlur","autoPauseVis","autoPauseAudio"->1;"musicVolume"->35;"sfxVolume"->90;"gfxResolution"->50;"directSensitivity"->100;"buttonsOpacity","buttonsSize"->100;else->0}
    private fun value(key:String)=prefs.getInt(key,default(key))
    private fun save(key:String,v:Int){
        val edit=prefs.edit().putInt(key,v)
        if(key=="soundToggle") edit.putBoolean("audio_on",v!=0)
        if(key=="musicToggle") edit.putBoolean("music_on",v!=0)
        edit.apply()
    }
    private fun round(c:Canvas,r:RectF,rad:Float,fill:Int,stroke:Int=Color.TRANSPARENT){
        p.style=Paint.Style.FILL;p.color=fill;c.drawRoundRect(r,rad,rad,p)
        if(stroke!=Color.TRANSPARENT){p.style=Paint.Style.STROKE;p.strokeWidth=1f;p.color=stroke;c.drawRoundRect(r,rad,rad,p)}
        p.style=Paint.Style.FILL
    }
    private fun txt(c:Canvas,s:String,x:Float,y:Float,size:Float,color:Int,align:Paint.Align=Paint.Align.LEFT,bold:Boolean=false){
        p.color=color;p.textSize=size;p.textAlign=align;p.typeface=if(bold) android.graphics.Typeface.create("sans-serif",android.graphics.Typeface.BOLD) else android.graphics.Typeface.create("sans-serif",0);c.drawText(s,x,y,p)
    }
    override fun onDraw(c:Canvas){
        val w=width.toFloat();val h=height.toFloat();c.drawColor(Color.rgb(5,9,20))
        val scale=min(w/360f,h/640f).coerceAtLeast(.65f);c.save();c.scale(scale,scale)
        val cw= min(520f,w/scale-28f);val left=(w/scale-cw)/2;val rtl=language=="ar"
        txt(c,if(rtl)"الإعدادات" else "SETTINGS",w/scale/2,36f,23f,cyan,Paint.Align.CENTER,true)
        txt(c,if(rtl)"عودة" else "BACK",left+12,34f,13f,purple)
        val tabY=52f;val gap=5f;val tw=(cw-gap*3)/4
        for(i in 0..3){val x=left+i*(tw+gap);round(c,RectF(x,tabY,x+tw,tabY+39),10f,if(tab==i)Color.rgb(9,62,78) else panel,if(tab==i)cyan else line);txt(c,if(rtl)tabs[i] else tabsEn[i],x+tw/2,tabY+25,if(rtl)11f else 10f,if(tab==i)cyan else Color.LTGRAY,Paint.Align.CENTER,true)}
        c.save();c.clipRect(left,102f,left+cw,h/scale-12f);c.translate(0f,-scroll)
        var y=111f
        for(item in rows[tab]){
            val key=item.key;val label=title(when(key){"soundToggle"->"sound";"musicToggle"->"music";"musicStyleSeg"->"musicStyle";"gfxResolution"->"gfxResolution";"fpsCapToggle"->"fpsCap";"autoQualityToggle"->"autoQuality";"controlTypeSelector"->"controlType_title";"joystickPosition"->"joyPos_title";"hudEditBtn"->"hudEdit_btn";"languageBtn"->"language";"diffSeg"->"difficulty";"vibToggle"->"vibration";"dashAutoToggle"->"dash_title";"autoPauseToggle"->"autoPause_title";"autoPauseBlur"->"autoPause_blur";"autoPauseVis"->"autoPause_visibility";"autoPauseAudio"->"autoPause_audio";else->key})
            val r=RectF(left,y,left+cw,y+if(item.type==1)78f else 58f)
            round(c,r,12f,panel,line)
            txt(c,label,if(rtl)r.right-13 else r.left+13,y+23,13f,Color.rgb(220,230,242),if(rtl)Paint.Align.RIGHT else Paint.Align.LEFT)
            when(item.type){
                0->{val on=value(key)!=0;val bx=if(rtl)r.left+13 else r.right-55;round(c,RectF(bx,y+10,bx+42,y+32),12f,if(on)Color.rgb(8,100,113) else Color.rgb(43,52,68),if(on)cyan else line);round(c,RectF(if(on)bx+22 else bx+2,y+12,if(on)bx+40 else bx+20,y+30),10f,Color.WHITE)}
                1->{val v=prefs.getInt(key,if(key=="musicVolume")35 else if(key=="sfxVolume")90 else if(key=="directSensitivity")100 else 100);val pct=((v-item.min).toFloat()/(item.max-item.min)).coerceIn(0f,1f);txt(c,if(key=="gfxResolution")String.format("%.2fx",if (v <= 50) .5f + v / 100f else v / 50f) else "$v",r.right-13,y+23,11f,cyan,Paint.Align.RIGHT,true);round(c,RectF(r.left+13,y+47,r.right-13,y+53),3f,Color.rgb(38,52,70));round(c,RectF(r.left+13,y+47,r.left+13+(r.width()-26)*pct,y+53),3f,cyan)}
                2->{val idx=value(key).coerceIn(0,2);val n=item.choices.size;val sw=(cw-26)/n;for(i in 0 until n){val sx=r.left+13+i*sw;round(c,RectF(sx,y+33,sx+sw-4,y+51),7f,if(i==idx)Color.rgb(8,78,94) else Color.rgb(20,31,51),if(i==idx)cyan else line);txt(c,item.choices[i],sx+(sw-4)/2,y+46,10f,if(i==idx)cyan else Color.LTGRAY,Paint.Align.CENTER)}}
                3->{val v=if(key=="languageBtn")prefs.getString("language","ar")?:"ar" else "";val s=if(key=="languageBtn")languages.indexOf(v).let{if(it<0)0 else it}.let{languages[it].uppercase()} else if(rtl)"تعديل" else "EDIT";round(c,RectF(r.right-90,y+8,r.right-12,y+48),9f,Color.rgb(8,66,80),cyan);txt(c,s,r.right-51,y+33,12f,cyan,Paint.Align.CENTER,true)}
            }
            y+=r.height()+8
        }
        contentBottom=y; c.restore();c.restore()
    }
    override fun onTouchEvent(e:MotionEvent):Boolean{
        val scale=min(width/360f,height/640f).coerceAtLeast(.65f);val x=e.x/scale;val y=e.y/scale
        val cw=min(520f,width/scale-28f);val left=(width/scale-cw)/2
        when(e.actionMasked){
            MotionEvent.ACTION_DOWN->{downX=x;downY=y;moved=false;return true}
            MotionEvent.ACTION_MOVE->{if(kotlin.math.abs(y-downY)>8)moved=true;if(moved&&downY>102){scroll=(scroll+(downY-y)).coerceIn(0f,max(0f,contentBottom-height/scale+115f));downY=y;invalidate()};return true}
            MotionEvent.ACTION_UP->{
                if(moved)return true
                if(y<43&&x<left+75){onBack();return true}
                if(y in 52f..92f){val tw=(cw-15)/4;tab=((x-left)/(tw+5)).toInt().coerceIn(0,3);scroll=0f;invalidate();return true}
                if(y<102)return true
                var rowY=111f-scroll
                for(item in rows[tab]){
                    val rh=if(item.type==1)78f else 58f
                    if(y>=rowY&&y<=rowY+rh){
                        val key=item.key
                        when(item.type){
                            0->save(key,if(value(key)==0)1 else 0)
                            1->{val ratio=((x-left-13)/(cw-26)).coerceIn(0f,1f);val raw=item.min+(ratio*(item.max-item.min));save(key,(item.min+((raw-item.min)/item.step).toInt()*item.step).coerceIn(item.min,item.max))}
                            2->save(key,(((x-left-13)/((cw-26)/item.choices.size)).toInt()).coerceIn(0,item.choices.size-1))
                            3->{if(key=="languageBtn"){val cur=prefs.getString("language","ar")?:"ar";val next=languages[(languages.indexOf(cur)+1).mod(languages.size)];prefs.edit().putString("language",next).apply()}}
                        }
                        invalidate();return true
                    }
                    rowY+=rh+8
                }
            }
        }
        return true
    }
}
