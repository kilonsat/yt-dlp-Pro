# قواعد R8 للإصدار. إن فشل بناء الإصدار برسالة "Missing classes"،
# انسخ محتوى app/build/outputs/mapping/release/missing_rules.txt إلى هنا.

# مكتبة youtubedl-android: تستخدم التسلسل/الانعكاس لقراءة ناتج yt-dlp
-keep class com.yausername.** { *; }
-keep class kotlinx.serialization.** { *; }
-keepclassmembers class **$$serializer { *; }
-keepclassmembers @kotlinx.serialization.Serializable class ** { *; }
-keep class com.fasterxml.jackson.** { *; }
-keepattributes *Annotation*, InnerClasses, Signature

# مكتبات مساعدة تذكرها المكتبة ولا تلزم وقت التشغيل
-dontwarn org.apache.commons.compress.**
-dontwarn org.tukaani.xz.**
-dontwarn javax.annotation.**
-dontwarn java.lang.invoke.StringConcatFactory
