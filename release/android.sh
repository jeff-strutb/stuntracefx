#!/bin/sh
# release/android.sh BUILD ARCH OUT.apk: the app of one processor's Android build, a cmake build folder of
# native/stuntracefx (nshvc_game leaves the library, the shaders and the icon in its apk/): with the first launch's
# classes (native/setup/java), signed and aligned. For Android 8 and later.
#
#   ARCH: arm64-v8a or x86_64
#   env: VERSION, VERSION_CODE   what the app says it is
#        ANDROID_HOME, ANDROID_NDK_HOME
#        ANDROID_KEYSTORE, ANDROID_KEY_ALIAS, ANDROID_KEY_PASS   the key that signs it (default: one made here, for a
#                                test; an app is updated only by one with the same key)
#
# The app is called com.nativeshvc.stuntracefx, as every Android build of the game has been.
set -e
BUILD=$1 ABI=$2 APK=$3
JAVA=$(cd "$(dirname "$0")/../native/setup/java" && pwd)
SDK=${ANDROID_HOME:-/opt/homebrew/share/android-commandlinetools}
NDK=${ANDROID_NDK_HOME:-/opt/homebrew/share/android-ndk}
TOOLS=$(ls -d "$SDK"/build-tools/3[5-9]* 2>/dev/null | sort -V | tail -1)
JAR=$(ls "$SDK"/platforms/android-3[5-9]*/android.jar 2>/dev/null | sort -V | tail -1)
[ -x "$TOOLS/aapt2" ] && [ -f "$JAR" ] || { echo "android.sh: no Android SDK with build-tools and a platform, 35 or later (ANDROID_HOME)" >&2; exit 1; }
D=$BUILD/package
rm -rf "$D" "$APK"
mkdir -p "$D/lib/$ABI" "$D/classes" "$D/res/values" "$D/res/values-v28" "$D/res/values-v30"
"$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip | head -1)" --strip-unneeded -o "$D/lib/$ABI/libstuntracefx.so" "$BUILD/apk/lib/$ABI/libstuntracefx.so"
cp -R "$BUILD/apk/res/mipmap" "$D/res/"
# the whole screen, the part beside the camera too (28: at the short sides, 30: at any)
theme() {
    cat > "$D/res/$1/style.xml" <<EOF
<resources>
    <style name="Game" parent="@android:style/Theme.Material.NoActionBar.Fullscreen">
        <item name="android:windowBackground">@android:color/black</item>$2
    </style>
    <style name="Setup" parent="@android:style/Theme.Material.NoActionBar"/>
</resources>
EOF
}
theme values
theme values-v28 '
        <item name="android:windowLayoutInDisplayCutoutMode">shortEdges</item>'
theme values-v30 '
        <item name="android:windowLayoutInDisplayCutoutMode">always</item>'
CONFIG="orientation|screenSize|smallestScreenSize|screenLayout|density|keyboard|keyboardHidden|navigation|uiMode|touchscreen|fontScale|layoutDirection|locale"
cat > "$D/AndroidManifest.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="com.nativeshvc.stuntracefx"
    android:versionCode="${VERSION_CODE:-1}" android:versionName="${VERSION:-1.0}">
    <uses-sdk android:minSdkVersion="26" android:targetSdkVersion="35"/>
    <uses-feature android:name="android.hardware.vulkan.version" android:version="0x400000" android:required="true"/>
    <uses-feature android:name="android.hardware.touchscreen" android:required="false"/>
    <uses-feature android:name="android.hardware.gamepad" android:required="false"/>
    <application android:label="Stunt Race FX" android:icon="@mipmap/icon" android:hasCode="true" android:appCategory="game" android:isGame="true"
        android:extractNativeLibs="false" android:allowBackup="true" android:theme="@style/Game">
        <activity android:name="com.strutb.stuntracefx.LaunchActivity" android:exported="true">
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>
        <activity android:name="com.strutb.stuntracefx.SetupActivity" android:exported="false" android:process=":setup" android:theme="@style/Setup"
            android:screenOrientation="fullUser" android:resizeableActivity="true" android:configChanges="$CONFIG"/>
        <activity android:name="com.strutb.stuntracefx.GameActivity" android:exported="false" android:launchMode="singleTask"
            android:screenOrientation="fullUser" android:resizeableActivity="true" android:configChanges="$CONFIG">
            <meta-data android:name="android.app.lib_name" android:value="stuntracefx"/>
        </activity>
    </application>
</manifest>
EOF
"$TOOLS/aapt2" compile --dir "$D/res" -o "$D/res.zip"
"$TOOLS/aapt2" link -o "$D/unsigned.apk" -I "$JAR" --manifest "$D/AndroidManifest.xml" -A "$BUILD/apk/assets" "$D/res.zip"
javac --release 11 -Xlint:all,-options -Werror -cp "$JAR" -d "$D/classes" "$JAVA"/com/strutb/stuntracefx/*.java
find "$D/classes" -name '*.class' -exec "$TOOLS/d8" --release --min-api 26 --lib "$JAR" --output "$D" {} +
(cd "$D" && zip -q -X unsigned.apk classes.dex && zip -q -0 -r unsigned.apk lib)        # (the library as it is: the system maps it from the file)
KEY=${ANDROID_KEYSTORE:-$BUILD/debug.keystore}
ALIAS=${ANDROID_KEY_ALIAS:-debug}
KEYPASS=${ANDROID_KEY_PASS:-android}
export KEYPASS
[ -f "$KEY" ] || [ -n "$ANDROID_KEYSTORE" ] || keytool -genkeypair -keystore "$KEY" -storepass:env KEYPASS -keypass:env KEYPASS \
    -alias "$ALIAS" -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=debug" 2>/dev/null
"$TOOLS/zipalign" -f -P 16 4 "$D/unsigned.apk" "$APK"
"$TOOLS/apksigner" sign --ks "$KEY" --ks-pass env:KEYPASS --ks-key-alias "$ALIAS" --key-pass env:KEYPASS "$APK"
rm -f "$APK.idsig"
