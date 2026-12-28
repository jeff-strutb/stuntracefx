#!/bin/sh
# release/android_key.sh: once: make the key that signs every Android release. Asks for a password, and keeps it in this
# Mac's keychain, where build.sh reads it. Android updates an app only with the key it had: keep a copy of the file and the
# password somewhere else too. Neither belongs in the repository.
#
#   env: ANDROID_KEYSTORE   the file (default ~/srfx-android.keystore)
#        ANDROID_KEY_ITEM   the password's name in the keychain (default srfx-android-key)
set -e
KEY=${ANDROID_KEYSTORE:-$HOME/srfx-android.keystore}
ITEM=${ANDROID_KEY_ITEM:-srfx-android-key}
[ ! -e "$KEY" ] || { echo "android_key.sh: $KEY is there already, and stays as it is" >&2; exit 1; }
trap 'stty echo 2>/dev/null || true' EXIT
ask() { printf '%s' "$1" >&2; stty -echo 2>/dev/null || true; IFS= read -r REPLY; stty echo 2>/dev/null || true; echo >&2; }
ask "A password for the key (6 characters or more): "; PASS=$REPLY
ask "The same again: "
[ "$PASS" = "$REPLY" ] || { echo "android_key.sh: they are not the same; nothing made" >&2; exit 1; }
[ ${#PASS} -ge 6 ] || { echo "android_key.sh: too short; nothing made" >&2; exit 1; }
case $PASS in *[\"\\]*) echo 'android_key.sh: without " and \, please; nothing made' >&2; exit 1;; esac
export PASS
keytool -genkeypair -keystore "$KEY" -storetype PKCS12 -storepass:env PASS -alias release -keyalg RSA -keysize 4096 \
    -validity 18250 -dname "CN=Strut B\, LLC" 2>/dev/null
chmod 600 "$KEY"
printf 'add-generic-password -U -a release -s "%s" -w "%s"\n' "$ITEM" "$PASS" | security -i
[ "$(security find-generic-password -a release -s "$ITEM" -w)" = "$PASS" ] ||
    { echo "android_key.sh: the key is made, but the keychain did not take its password" >&2; exit 1; }
echo "made $KEY. Keep a copy of it, and of the password, somewhere else."
