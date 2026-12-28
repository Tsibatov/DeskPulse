[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [简体中文](README.zh-CN.md)

# DeskPulse

Un widget para Windows 11 x64 que muestra el uso de CPU, GPU, RAM y memoria de vídeo. Ordena las aplicaciones por consumo, consulta el desglose de memoria o usa la superposición mientras juegas. Los clics pasan a la aplicación que tienes debajo.

**[Descargar la versión portátil](https://github.com/Tsibatov/DeskPulse/releases/latest)** · [Licencia MIT](LICENSE)

Ejecuta `DeskPulse.exe` y pulsa **Win+D**. Haz clic derecho en el icono de la bandeja para cambiar el idioma, el intervalo de actualización, la pantalla, la opacidad o el inicio automático. La primera vez se usa el idioma de Windows si está disponible y, en caso contrario, el inglés.

- **Ctrl+Alt+O** alterna entre el escritorio y la superposición.
- **Ctrl+Alt+H** oculta o restaura la superposición.
- Mantén pulsadas **Ctrl+Alt** y arrastra con el botón izquierdo para mover la superposición.

Pulsa el encabezado de una columna para ordenar las aplicaciones. Guarda los cambios antes de confirmar el cierre de una ventana compatible. DeskPulse solicita el cierre normal sin forzar la terminación de procesos.

## Datos locales

Los ajustes se guardan en `HKCU\Software\DeskPulse`. El diagnóstico de bloqueos está desactivado por defecto. Si lo activas, cada sesión guarda los últimos 15 minutos de datos numéricos con marcas de tiempo en un CSV en `%LOCALAPPDATA%\DeskPulse\Diagnostics`. Ocultar el widget no detiene la grabación. Los archivos anteriores se conservan hasta que los borres. DeskPulse no envía datos a Internet. Revisa los nombres de las aplicaciones antes de compartir capturas.

## Compilación y pruebas

Instala Visual Studio 2022 con Desarrollo para el escritorio con C++ y el SDK de Windows. Ejecuta estos comandos desde la raíz del proyecto en el símbolo del sistema.

```bat
build.cmd out
build.cmd out test
```

El archivo resultante es `out\DeskPulse.exe`. Las pruebas requieren una sesión interactiva de Windows y usan contadores reales, una ventana temporal y un escritorio aislado.

La versión portátil no incluye NVIDIA FrameView SDK. Para ver los FPS y las temperaturas en equipos compatibles, instala el SDK por separado en la ubicación predeterminada y ejecuta `set DESKPULSE_FRAMEVIEW=1` antes de compilar. El SDK tiene su propia licencia.
