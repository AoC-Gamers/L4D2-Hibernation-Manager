# API de hibernación

Incluye `<l4d2_hibernation>` en el plugin. Para dependencias opcionales, la
biblioteca es `l4d2_hibernation`. Sus natives están disponibles al registrarse
la biblioteca. El ZIP incluye el archivo `.autoload` para cargar la extensión
al iniciar SourceMod.

| Interfaz | Comportamiento |
| --- | --- |
| `l4d2_hibernation_block` | `1` impide nuevas entradas. `0` deja la decisión al motor y al forward. |
| `L4D2_OnHibernationEnter_Pre()` | Se emite antes de la transición. `Plugin_Handled` o `Plugin_Stop` la aplazan. |
| `L4D2_OnHibernationEnter_Post()` | Se emite al volver del motor con el servidor en hibernación. La limpieza del motor ya se ejecutó. |
| `L4D2_OnHibernationExit_Post()` | Se emite tras un despertar efectivo. Un jugador que se está conectando puede seguir en el proceso de carga. |
| `L4D2_Hibernation_IsHibernating()` | Consulta el estado actual del objeto servidor. También sirve en carga tardía. |
| `L4D2_Hibernation_IsBlocked()` | Indica si hay un bloqueo manual o una pausa breve por un veto reciente. |

El bloqueo manual evita consultar a los plugins para un intento de entrada.
Tras un veto, la extensión espera al menos 250 ms de tiempo monotónico antes
de volver a consultar, si el motor hace otro intento. La cvar afecta a futuras
entradas. Configurarla mientras el servidor duerme no fuerza un despertar.

Usa el forward previo para consultar estado que el plugin ya mantiene, como
un cierre de demo en proceso. El callback debe devolver el control de inmediato.
La extensión sigue las transiciones efectivas. El aviso posterior de entrada
cubre toda la transición, incluida la limpieza de bots. El motor sigue
pudiendo despertar sin veto.

Si el motor vuelve a cambiar de estado dentro de la misma llamada, el forward
posterior refleja el estado final. Si vuelve al estado inicial antes de
terminar la llamada, no se emite un aviso posterior.

## Enlaces con el motor

La configuración `l4d2_hibernation.games.txt` resuelve en `engine_srv.so` el
número de build, el objeto del servidor, la consulta de estado y la función de
transición. Un build distinto de 10097 o un selector sin resolver hace fallar
la carga con el diagnóstico en consola. La prueba nativa local cubre la
política con un motor simulado.

## Validación en SRCDS

En Linux x86 con el motor 10097 se comprobó la carga y recarga de la ConVar,
el bloqueo manual antes del forward, el veto de un plugin y una transición
completa. La sonda recibió un aviso de entrada y uno de salida. El despertar
se provocó con `sv_hibernate_when_empty 0` mientras el bloqueo manual seguía
activo.

Con la política de reinicio del perfil apartada durante el ensayo, cambiar
`sb_all_bot_game` a `0` puso `sv_hibernate_when_empty` en `1`. SourceTV dejó
de emitir al hibernar y volvió al recargar el mapa después del despertar.
