# Android forms on Windows

Keep the installed `android` directory alongside `vay.exe`. For a checkout, set
`VAY_ANDROID_HOST` to the absolute path of this trusted directory. The CLI runs
its PowerShell script with the system's Windows PowerShell policy.

```powershell
vay android doctor
vay android new Invoice
vay android build Invoice/main.vay Invoice/build -Package dev.example.invoice
vay android pack Invoice/main.vay Invoice/phone -Abi arm64-v8a
vay android run Invoice/main.vay Invoice/run -Serial emulator-5554
vay android debug Invoice/main.vay Invoice/debug -Serial emulator-5554
```

Use a fresh output path every time. Both build and pack produce a signed
`form-debug.apk` by default. The native compiler generates JNI code for the
[named form subset](../named.md). Android widgets and activity lifecycle use
a Java host. No Gradle project, browser, JavaScript or downloaded dependencies
are required during the build. This path produces APKs only. It does not
convert arbitrary desktop programs, produce AAB files or bundle a debugger.

## Toolchain

* Install Android SDK platforms (API 26+), stable build tools 35.0.0+,
  platform tools and a JDK 17+ with javac and jar. Use Android Studio's
  SDK Manager to install these components. Select tools with `-Sdk DIR`,
  `-Jdk DIR`, `-ToolsVersion 37.0.0` and `-Api 35`. The default selects the
  highest installed integer API and complete stable build tools. The minimum
  device API remains 26. Discovery checks ANDROID_HOME, ANDROID_SDK_ROOT,
  the LocalAppData SDK directory, JAVA_HOME, Android Studio's JBR and PATH.
  This checkout also recognizes E:/AndroidSDK and E:/androidstudio/jbr.
* Install a Windows LLVM Android NDK via SDK Manager. Use `-Ndk DIR`,
  ANDROID_NDK_HOME or ANDROID_NDK_ROOT. Otherwise the latest complete
  side-by-side NDK wins. For freestanding forms, Zig can substitute via
  `-Zig EXE`, VAY_ZIG or PATH. Set ZIG_GLOBAL_CACHE_DIR and
  ZIG_LOCAL_CACHE_DIR to control compiler cache locations.
* Use a local Android debug keystore at `$HOME/.android/debug.keystore`
  or specify `-Keystore FILE`. To create a separate development key once,
  run the following JDK command. These credentials are public debug defaults.

```powershell
keytool -genkeypair -keystore debug.keystore -storepass android -keypass android -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
vay android build Invoice/main.vay Invoice/local -Keystore debug.keystore
```

For release, supply a private signing key and inject VAY_STORE_PASS and
VAY_KEY_PASS through your secret manager. Keep the keystore outside the
project. Signing errors prevent publication of the final package name.

```powershell
vay android pack Invoice/main.vay Invoice/release -Package dev.example.invoice -Release -Keystore D:/keys/upload.jks -Alias upload
```

The resulting `form-release.apk` disables debugging. The host uses a fixed
version code 1 and display label VAY Forms. Select a unique package ID to
avoid replacing another form. Run and debug install with adb install -r.
Doctor lists attached devices and running emulators. Connect and authorize
one device, or specify its serial explicitly. Debug requests an Android
wait-for-debugger launch. Attach a debugger separately.

The ABI filter accepts arm64-v8a, armeabi-v7a, x86 and x86_64. All four
ship by default. Validation checks signatures, zip alignment, manifest and
DEX presence, and the native ELF machine for every requested ABI. These
checks do not prove toolchain provenance or successful device execution.

## Verification

```powershell
python verify_cli.py C:/tools/vay.exe --scratch E:/scratch
```

This test uses the default debug keystore, builds universal and single-ABI
APKs and checks common error paths. It never installs an APK. Device tests
are separate in `verify_device.py`.
