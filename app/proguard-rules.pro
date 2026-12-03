# JNI: native-lib.cpp looks these up by name (Java_com_oussama_neonrift_*), and calls back into Kotlin.
-keepclasseswithmembernames class * { native <methods>; }
-keep class com.oussama.neonrift.NativeGameView { *; }
-keep class com.oussama.neonrift.MainActivity { *; }
-keep class com.oussama.neonrift.PlayGamesBridge { *; }
-keep class com.oussama.neonrift.AdsBridge { *; }
-keepattributes SourceFile,LineNumberTable
