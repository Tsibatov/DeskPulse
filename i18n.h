#pragma once
#include <windows.h>
namespace pulse::i18n {
enum class Key {
    windowManager,
    explorer,
    services,
    defender,
    search,
    tasks,
    compression,
    notepad,
    zero,
    tiny,
    mb,
    gb,
    noData,
    usage,
    ram,
    apps,
    memory,
    privateRam,
    shared,
    overlap,
    pools,
    cache,
    inRam,
    available,
    standby,
    confirm,
    sent,
    cancelled,
    unavailable,
    cancel,
    back,
    close,
    idle,
    of,
    free,
    noBreakdown,
    visible,
    other,
    parsec,
    unsafe,
    noWindow,
    many,
    busy,
    tipOverlay,
    tipHidden,
    tipUsage,
    tipHide,
    tipShow,
    tipSwitch,
    chat,
    tabs,
    save,
    saved,
    changed,
    folderError,
    busyH,
    busyO,
    startupError,
    restoreKey,
    restore,
    overlayKey,
    overlay,
    move,
    graphs,
    strip,
    sensors,
    missing,
    mouse,
    tl,
    tr,
    bl,
    br,
    position,
    pointer,
    monitor,
    opacity,
    switchMode,
    visibility,
    settings,
    show,
    hideKey,
    hide,
    hideDesktop,
    compact,
    details,
    overview,
    both,
    systemRam,
    videoRam,
    one,
    two,
    five,
    interval,
    reset,
    startup,
    record,
    folder,
    writeError,
    diagnostics,
    exit,
    title,
    screen,
    primary,
    overlayTitle,
    count
};
inline constexpr PCWSTR names[]{L"English", L"Русский", L"Español", L"简体中文"};
inline constexpr PCWSTR labels[][4]{
    {L"Window Manager", L"Диспетчер окон", L"Gestor de ventanas", L"桌面窗口管理器"}, // windowManager
    {L"File Explorer", L"Проводник", L"Explorador", L"文件资源管理器"}, // explorer
    {L"Windows Services", L"Службы Windows", L"Servicios de Windows", L"Windows 服务"}, // services
    {L"Windows Defender", L"Защитник Windows", L"Windows Defender", L"Windows Defender"}, // defender
    {L"Windows Search", L"Поиск Windows", L"Búsqueda de Windows", L"Windows 搜索"}, // search
    {L"Task Manager", L"Диспетчер задач", L"Administrador de tareas", L"任务管理器"}, // tasks
    {L"Memory compression", L"Сжатие памяти", L"Compresión de memoria", L"内存压缩"}, // compression
    {L"Notepad", L"Блокнот", L"Bloc de notas", L"记事本"}, // notepad
    {L"0 MB", L"0 МБ", L"0 MB", L"0 MB"}, // zero
    {L"<1 MB", L"<1 МБ", L"<1 MB", L"<1 MB"}, // tiny
    {L" MB", L" МБ", L" MB", L" MB"}, // mb
    {L" GB", L" ГБ", L" GB", L" GB"}, // gb
    {L"No data", L"Нет данных", L"Sin datos", L"暂无数据"}, // noData
    {L"Usage", L"Нагрузка", L"Uso", L"系统负载"}, // usage
    {L"RAM", L"ОЗУ", L"RAM", L"内存"}, // ram
    {L"Apps", L"Приложения", L"Aplicaciones", L"应用"}, // apps
    {L"Memory", L"Память", L"Memoria", L"内存"}, // memory
    {L"Private process memory", L"Своя память процессов", L"Memoria privada de procesos", L"进程专用内存"}, // privateRam
    {L"Shared memory and other", L"Общая память и прочее", L"Memoria compartida y otros", L"共享内存及其他"}, // shared
    {L"These values may overlap", L"Эти показатели могут пересекаться", L"Los valores pueden solaparse", L"以下数值可能有重叠"}, // overlap
    {L"Kernel and driver pools", L"Пулы ядра и драйверов", L"Memoria del núcleo y drivers", L"内核和驱动程序内存池"}, // pools
    {L"Active system cache", L"Активный системный кэш", L"Caché activa del sistema", L"活动系统缓存"}, // cache
    {L" in RAM", L" в ОЗУ", L" en RAM", L" 占用的内存"}, // inRam
    {L"Available to apps", L"Доступно программам", L"Disponible para aplicaciones", L"应用可用内存"}, // available
    {L"Of which on standby", L"Из них в резервном кэше", L"En espera (incluida)", L"其中待机缓存"}, // standby
    {L"Close window?", L"Закрыть окно?", L"¿Cerrar ventana?", L"关闭窗口？"}, // confirm
    {L"Request sent", L"Запрос отправлен", L"Solicitud enviada", L"已发送请求"}, // sent
    {L"Request cancelled", L"Запрос отменён", L"Solicitud cancelada", L"请求已取消"}, // cancelled
    {L"Cannot close window", L"Закрытие недоступно", L"No se puede cerrar", L"无法关闭窗口"}, // unavailable
    {L"Cancel", L"Отмена", L"Cancelar", L"取消"}, // cancel
    {L"Back", L"Назад", L"Volver", L"返回"}, // back
    {L"Close window", L"Закрыть окно", L"Cerrar ventana", L"关闭窗口"}, // close
    {L"No active apps", L"Нет активных приложений", L"Sin aplicaciones activas", L"没有活动应用"}, // idle
    {L" of ", L" из ", L" de ", L" / "}, // of
    {L"Available ", L"Доступно ", L"Disponible ", L"可用 "}, // free
    {L"RAM breakdown unavailable", L"Разбивка ОЗУ недоступна", L"Desglose de RAM no disponible", L"内存明细不可用"}, // noBreakdown
    {L"Visible rows", L"Видимые строки", L"Filas visibles", L"当前显示的行"}, // visible
    {L"Other processes", L"Остальные процессы", L"Otros procesos", L"其他进程"}, // other
    {L"Closing Parsec may disconnect your remote session.", L"Закрытие Parsec может прервать удалённый доступ к компьютеру.", L"Cerrar Parsec puede interrumpir el acceso remoto.", L"关闭 Parsec 可能会中断远程连接。"}, // parsec
    {L"DeskPulse cannot safely close this process.", L"Для этого процесса безопасное закрытие из виджета недоступно.", L"DeskPulse no puede cerrar este proceso de forma segura.", L"DeskPulse 无法安全关闭此进程。"}, // unsafe
    {L"No window available. Background processes keep running.", L"Нет доступного окна. Фоновые процессы виджет не останавливает.", L"No hay ventanas disponibles. Los procesos en segundo plano siguen activos.", L"没有可用窗口。后台进程会继续运行。"}, // noWindow
    {L"Multiple windows open. Close the one you want in the app.", L"Открыто несколько окон. Закрой нужное в самом приложении.", L"Hay varias ventanas abiertas. Cierra la que quieras desde la aplicación.", L"有多个窗口。请在应用中关闭所需窗口。"}, // many
    {L"The window is busy or protected. Check the app.", L"Окно занято или защищено. Проверь его в самом приложении.", L"La ventana está ocupada o protegida. Revisa la aplicación.", L"窗口正忙或受保护。请检查应用。"}, // busy
    {L"DeskPulse · Overlay\nCtrl+Alt + drag to move", L"DeskPulse · Оверлей\nCtrl+Alt и ЛКМ — переместить", L"DeskPulse · Superposición\nCtrl+Alt + arrastrar para mover", L"DeskPulse · 悬浮窗\n按住 Ctrl+Alt 拖动"}, // tipOverlay
    {L"DeskPulse · Hidden\nClick to restore", L"DeskPulse · Скрыт\nЩелчок — вернуть виджет", L"DeskPulse · Oculto\nClic para mostrar", L"DeskPulse · 已隐藏\n单击恢复"}, // tipHidden
    {L"DeskPulse · Usage\nClick to hide", L"DeskPulse · Нагрузка\nЩелчок — скрыть виджет", L"DeskPulse · Uso\nClic para ocultar", L"DeskPulse · 系统负载\n单击隐藏"}, // tipUsage
    {L"\nCtrl+Alt+H — hide overlay", L"\nCtrl+Alt+H — скрыть оверлей", L"\nCtrl+Alt+H — ocultar", L"\nCtrl+Alt+H — 隐藏悬浮窗"}, // tipHide
    {L"\nCtrl+Alt+H — show overlay", L"\nCtrl+Alt+H — показать оверлей", L"\nCtrl+Alt+H — mostrar", L"\nCtrl+Alt+H — 显示悬浮窗"}, // tipShow
    {L"\nCtrl+Alt+O — switch mode", L"\nCtrl+Alt+O — сменить режим", L"\nCtrl+Alt+O — modo", L"\nCtrl+Alt+O — 切换模式"}, // tipSwitch
    {L"Closing this Codex chat may interrupt work. Wait for tasks to finish.", L"Это окно Codex с чатом. Текущая работа может прерваться. Сначала дождись завершения задач.", L"Cerrar este chat de Codex puede interrumpir las tareas. Espera a que terminen.", L"关闭此 Codex 对话可能中断工作。请等待任务完成。"}, // chat
    {L"This closes all tabs in this window. Check downloads and unsaved work.", L"Закроются вкладки этого окна. Проверь незаконченные загрузки и несохранённые данные.", L"Se cerrarán todas las pestañas de esta ventana. Revisa las descargas y guarda los cambios.", L"将关闭此窗口的所有标签页。请检查下载并保存工作。"}, // tabs
    {L"Save your work. The window will close normally. The app may stay in the tray.", L"Сохрани важные данные. Окно закроется обычным способом. Программа может остаться в трее.", L"Guarda los cambios. La ventana se cerrará normalmente. La aplicación puede seguir en la bandeja.", L"请先保存工作。窗口将正常关闭，应用可能会留在托盘。"}, // save
    {L"The app may ask you to save or minimize to the tray.", L"Приложение может попросить сохранить данные или свернуться в трей.", L"La aplicación puede pedirte que guardes los cambios o minimizarse a la bandeja.", L"应用可能会提示保存或最小化到托盘。"}, // saved
    {L"Window changed or unavailable. No request sent.", L"Окно изменилось или больше недоступно. Команда не отправлена.", L"La ventana cambió o ya no está disponible. No se envió la solicitud.", L"窗口已更改或不可用。未发送请求。"}, // changed
    {L"Could not open the log folder.", L"Не удалось открыть папку журнала.", L"No se pudo abrir la carpeta de registros.", L"无法打开日志文件夹。"}, // folderError
    {L"Ctrl+Alt+H is in use. Use the DeskPulse menu.", L"Ctrl+Alt+H занято. Используй меню DeskPulse.", L"Ctrl+Alt+H ya está en uso. Usa el menú de DeskPulse.", L"Ctrl+Alt+H 已占用。请使用 DeskPulse 菜单。"}, // busyH
    {L"Ctrl+Alt+O is in use. Use the DeskPulse menu.", L"Ctrl+Alt+O занято. Оверлей доступен в меню DeskPulse.", L"Ctrl+Alt+O ya está en uso. Usa el menú de DeskPulse.", L"Ctrl+Alt+O 已占用。请使用 DeskPulse 菜单。"}, // busyO
    {L"Could not change the startup setting.", L"Не удалось изменить запуск при входе в Windows.", L"No se pudo cambiar el inicio automático.", L"无法更改登录时启动设置。"}, // startupError
    {L"Restore overlay\tCtrl+Alt+H", L"Вернуть оверлей\tCtrl+Alt+H", L"Restaurar superposición\tCtrl+Alt+H", L"恢复悬浮窗\tCtrl+Alt+H"}, // restoreKey
    {L"Restore overlay", L"Вернуть оверлей", L"Restaurar superposición", L"恢复悬浮窗"}, // restore
    {L"Always-on-top overlay\tCtrl+Alt+O", L"Оверлей поверх окон\tCtrl+Alt+O", L"Superposición siempre visible\tCtrl+Alt+O", L"置顶悬浮窗\tCtrl+Alt+O"}, // overlayKey
    {L"Always-on-top overlay", L"Оверлей поверх окон", L"Superposición siempre visible", L"置顶悬浮窗"}, // overlay
    {L"Move overlay\tCtrl+Alt + drag", L"Переместить оверлей\tCtrl+Alt + ЛКМ", L"Mover superposición\tCtrl+Alt + arrastrar", L"移动悬浮窗\tCtrl+Alt + 拖动"}, // move
    {L"Graphs", L"С графиками", L"Gráficos", L"图表"}, // graphs
    {L"Single row", L"В одну строку", L"Una sola fila", L"单行"}, // strip
    {L"FPS and temperatures", L"FPS и температуры", L"FPS y temperaturas", L"帧率和温度"}, // sensors
    {L"FPS and temperatures · no FrameView", L"FPS и температуры · нет FrameView", L"FPS y temperaturas · sin FrameView", L"帧率和温度 · 无 FrameView"}, // missing
    {L"Move with mouse\tCtrl+Alt + drag", L"Переместить мышью\tCtrl+Alt + ЛКМ", L"Mover con el ratón\tCtrl+Alt + arrastrar", L"用鼠标移动\tCtrl+Alt + 拖动"}, // mouse
    {L"Top left", L"Сверху слева", L"Arriba a la izquierda", L"左上"}, // tl
    {L"Top right", L"Сверху справа", L"Arriba a la derecha", L"右上"}, // tr
    {L"Bottom left", L"Снизу слева", L"Abajo a la izquierda", L"左下"}, // bl
    {L"Bottom right", L"Снизу справа", L"Abajo a la derecha", L"右下"}, // br
    {L"Position", L"Положение", L"Posición", L"位置"}, // position
    {L"Under pointer when enabled", L"Под указателем при включении", L"Bajo el puntero al activar", L"启用时指针所在的显示器"}, // pointer
    {L"Display", L"Монитор", L"Pantalla", L"显示器"}, // monitor
    {L"Opacity", L"Непрозрачность", L"Opacidad", L"不透明度"}, // opacity
    {L"Switch mode\tCtrl+Alt+O", L"Сменить режим\tCtrl+Alt+O", L"Cambiar modo\tCtrl+Alt+O", L"切换模式\tCtrl+Alt+O"}, // switchMode
    {L"Hide or restore overlay\tCtrl+Alt+H", L"Скрыть или вернуть оверлей\tCtrl+Alt+H", L"Ocultar o restaurar superposición\tCtrl+Alt+H", L"隐藏或恢复悬浮窗\tCtrl+Alt+H"}, // visibility
    {L"Overlay settings", L"Настройки оверлея", L"Ajustes de superposición", L"悬浮窗设置"}, // settings
    {L"Show on desktop", L"Показать на рабочем столе", L"Mostrar en el escritorio", L"在桌面显示"}, // show
    {L"Hide completely\tCtrl+Alt+H", L"Скрыть полностью\tCtrl+Alt+H", L"Ocultar por completo\tCtrl+Alt+H", L"完全隐藏\tCtrl+Alt+H"}, // hideKey
    {L"Hide completely", L"Скрыть полностью", L"Ocultar por completo", L"完全隐藏"}, // hide
    {L"Hide from desktop", L"Скрыть с рабочего стола", L"Ocultar del escritorio", L"从桌面隐藏"}, // hideDesktop
    {L"Compact view", L"Компактный вид", L"Vista compacta", L"紧凑视图"}, // compact
    {L"RAM details", L"Подробнее об ОЗУ", L"Detalles de RAM", L"内存详情"}, // details
    {L"Overview", L"Общий обзор", L"Resumen", L"概览"}, // overview
    {L"GPU · both adapters", L"GPU · обе карты", L"GPU · ambas tarjetas", L"GPU · 两块显卡"}, // both
    {L"System memory", L"Оперативная память", L"Memoria RAM", L"系统内存"}, // systemRam
    {L"Video memory", L"Видеопамять", L"Memoria de vídeo", L"显存"}, // videoRam
    {L"Every second", L"Раз в секунду", L"Cada segundo", L"每秒"}, // one
    {L"Every 2 seconds", L"Раз в 2 секунды", L"Cada 2 segundos", L"每 2 秒"}, // two
    {L"Every 5 seconds", L"Раз в 5 секунд", L"Cada 5 segundos", L"每 5 秒"}, // five
    {L"Refresh interval", L"Обновление", L"Intervalo de actualización", L"刷新间隔"}, // interval
    {L"Reset to top right", L"Вернуть в правый верхний угол", L"Volver a la esquina superior derecha", L"移回右上角"}, // reset
    {L"Run at sign-in", L"Запускать при входе в Windows", L"Iniciar al iniciar sesión", L"登录时启动"}, // startup
    {L"Record the last 15 minutes", L"Записывать последние 15 минут", L"Registrar los últimos 15 minutos", L"记录最近 15 分钟"}, // record
    {L"Open log folder", L"Открыть папку журнала", L"Abrir carpeta de registros", L"打开日志文件夹"}, // folder
    {L"Diagnostics · write error", L"Диагностика · ошибка записи", L"Diagnóstico · error de escritura", L"诊断 · 写入错误"}, // writeError
    {L"Freeze diagnostics", L"Диагностика зависаний", L"Diagnóstico de bloqueos", L"卡顿诊断"}, // diagnostics
    {L"Exit DeskPulse", L"Закрыть виджет", L"Salir de DeskPulse", L"退出 DeskPulse"}, // exit
    {L"DeskPulse · Usage", L"DeskPulse · Нагрузка", L"DeskPulse · Uso", L"DeskPulse · 系统负载"}, // title
    {L"Display ", L"Экран ", L"Pantalla ", L"显示器 "}, // screen
    {L" · primary", L" · основной", L" · principal", L" · 主显示器"}, // primary
    {L"DeskPulse · Overlay", L"DeskPulse · Оверлей", L"DeskPulse · Superposición", L"DeskPulse · 悬浮窗"}, // overlayTitle
};
static_assert(ARRAYSIZE(labels)==static_cast<unsigned>(Key::count));
inline DWORD systemLanguage(){
    switch(PRIMARYLANGID(GetUserDefaultUILanguage())){
    case LANG_RUSSIAN: return 1;
    case LANG_SPANISH: return 2;
    case LANG_CHINESE: return 3;
    default: return 0;
    }
}
// Only the UI thread reads these labels.
inline DWORD language=0;
inline PCWSTR get(Key key){return labels[static_cast<unsigned>(key)][language];}
}
