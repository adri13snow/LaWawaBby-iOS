# LaWawaBby en iPhone

## Sin Mac: compilar con GitHub Actions

1. Crea un repositorio en github.com y sube **todo** el contenido de esta carpeta (incluida `.github/`) más tu carpeta `assets/`. La carpeta `android/` no hace falta para iOS.
2. Pestaña **Actions** > **iOS build** > **Run workflow**. Tarda unos 20-30 minutos.
3. Al terminar, abre la ejecución y descarga **LaWawaBby-unsigned-ipa** (abajo, en Artifacts). Es un zip que contiene `LaWawaBby-unsigned.ipa`.
4. Instala **Sideloadly** (sideloadly.io, Windows o Mac), conecta el iPhone por cable, arrastra el `.ipa`, pon tu Apple ID y pulsa Start. Sideloadly lo firma con tu Apple ID gratuito.
5. En el iPhone: Ajustes > Privacidad y seguridad > **Modo desarrollador** (actívalo y reinicia), y luego Ajustes > General > VPN y gestión de dispositivos > confiar en tu Apple ID.

Con Apple ID gratuito la app caduca a los 7 días: hay que volver a instalarla con Sideloadly.
Para firmar en el propio workflow y subir a TestFlight hace falta la cuenta de pago (99 $/año).

---

## Con un Mac (alternativa)

Hace falta un Mac con **Xcode 15+** y **Qt 6.5 o superior con el kit "iOS"** (Qt Multimedia y Qt Shader Tools incluidos).

## Generar y ejecutar

```bash
# Desde la carpeta del proyecto. Cambia 6.8.0 por tu versión de Qt y pon tu Team ID de Apple.
~/Qt/6.8.0/ios/bin/qt-cmake -G Xcode -S . -B build-ios \
    -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM=XXXXXXXXXX
open build-ios/LaWawaBby.xcodeproj
```

En Xcode: elige tu iPhone arriba, pulsa Run. La primera vez, en el iPhone:
Ajustes > General > VPN y gestión de dispositivos > confiar en tu certificado.

Si `com.lawawa.bby` ya está cogido por otra cuenta, cámbialo en `CMakeLists.txt` (`MACOSX_BUNDLE_GUI_IDENTIFIER`).

## Qué hay específico de iOS

| Archivo | Para qué |
|---|---|
| `ios/Info.plist.in` | Audio en segundo plano, solo vertical, pantalla de arranque |
| `ios/LaunchScreen.storyboard` | Arranque con el fondo oscuro de la app (sin destello blanco) |
| `ios/Assets.xcassets` | Icono. **El actual es provisional**: sustituye `icon-1024.png` (1024x1024, sin transparencia) |
| `src/platform/AudioSession_ios.mm` | Sesión de audio, pausa por llamadas/Siri/auriculares, zona segura |
| `src/platform/DeviceInsets.*` | Expone la zona segura real al QML como `Insets` (usada por `Theme.safeTop/safeBottom`) |

La música incluida va en `assets/music` (se empaqueta como recurso). El audio sale por `QAudioSink`; Oboe es solo de Android.

## Qué probar primero en el iPhone

1. Que suene con el interruptor de silencio activado.
2. Que siga sonando al bloquear la pantalla.
3. Llamada o Siri durante la reproducción: debe pausar y reanudar al terminar.
4. Desconectar los auriculares: debe pausar.
5. Que nada quede tapado por el notch / Dynamic Island ni por la barra de gestos.
6. Importar música desde Archivos (el selector de iOS).
