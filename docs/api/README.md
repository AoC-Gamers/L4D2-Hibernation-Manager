# API de hibernación

Incluye `<l4d2_hibernation>` en el plugin. Para dependencias opcionales, la
biblioteca es `l4d2_hibernation`. Sus nativas están disponibles al registrarse
la biblioteca. El ZIP incluye el archivo `.autoload` para cargar la extensión
al iniciar SourceMod.

## ConVars

La extensión registra estas variables en el motor. Puedes consultar su valor
por nombre en la consola del servidor o con `FindConVar()` desde SourcePawn.

| ConVar | Predeterminado | Con `0` | Con `1` |
| --- | --- | --- | --- |
| `l4d2_hibernation_block` | `0` | Permite que el motor evalúe la entrada. | Impide nuevas entradas antes de consultar a los plugins. |
| `l4d2_hibernation_preserve_sourcetv` | `0` | Mantiene la limpieza habitual del motor. | Conserva el cliente maestro HLTV de SourceTV al hibernar. |

Activar `l4d2_hibernation_block` mientras el servidor duerme no lo despierta.
La disponibilidad de `l4d2_hibernation_preserve_sourcetv` depende de la
compatibilidad del motor. Consulta [Protección de SourceTV](#protección-de-sourcetv).

## Forwards

| Forward | Comportamiento |
| --- | --- |
| `L4D2_OnHibernationEnter_Pre()` | Se emite antes de la transición. `Plugin_Handled` o `Plugin_Stop` la aplazan. |
| `L4D2_OnHibernationEnter_Post()` | Se emite al volver del motor con el servidor en hibernación. La limpieza del motor ya se ejecutó. |
| `L4D2_OnHibernationExit_Post()` | Se emite tras un despertar efectivo. Un jugador que se está conectando puede seguir en el proceso de carga. |
| `L4D2_OnHibernationPulse()` | Se emite como máximo una vez por segundo mientras el servidor duerme. |

Tras un veto, la extensión espera al menos 250 ms de tiempo monotónico antes
de volver a consultar a los plugins si el motor hace otro intento.

Usa el forward previo para consultar estado que el plugin ya mantiene, como
un cierre de demo en proceso. El callback debe devolver el control de inmediato.
La extensión sigue las transiciones efectivas. El aviso posterior de entrada
cubre toda la transición, incluida la limpieza de bots. El motor sigue
pudiendo despertar sin veto.

Si el motor vuelve a cambiar de estado dentro de la misma llamada, el forward
posterior refleja el estado final. Si vuelve al estado inicial antes de
terminar la llamada, no se emite un aviso posterior.

## Nativas

| Nativa | Comportamiento |
| --- | --- |
| `L4D2_Hibernation_IsHibernating()` | Consulta el estado actual del objeto servidor. También sirve en carga tardía. |
| `L4D2_Hibernation_IsBlocked()` | Indica si hay un bloqueo manual, un plazo activo o una pausa breve por un veto reciente. |
| `L4D2_Hibernation_Enter()` | Pide al motor que evalúe la entrada y devuelve si quedó dormido. |
| `L4D2_Hibernation_Exit(int seconds = 0)` | Despierta y devuelve si quedó activo. Puede fijar un plazo mínimo despierto en segundos. |

## Control desde SourcePawn (0.3.0)

Llama a `Enter()` y `Exit()` con el mapa activo. Se rechazan con `false` las llamadas
sin mapa o dentro de los forwards de transición previa y posterior. Sí se
puede despertar desde `L4D2_OnHibernationPulse()`. Si se admiten versiones
anteriores, comprueba la disponibilidad de las nuevas nativas antes de usarlas.

`Enter()` devuelve `true` si ya duerme. Con una reserva o un bloqueo devuelve
`false`. En otro caso solicita la evaluación normal del motor, respetando los
clientes conectados, las cvars y los vetos. No modifica la configuración ni
encola un intento futuro.

`Exit(300)` protege la entrada durante al menos cinco minutos desde la
solicitud, incluso si ya estaba despierto. El plazo compartido usa el reloj
monotónico del proceso y se aplica antes de despertar. Solo puede ampliarse.
`Exit()` conserva el plazo vigente. Los segundos negativos generan un error
de nativa. Descargar el consumidor no cancela el plazo. Al vencer, el motor
puede volver a dormir si se cumplen las condiciones normales. No se fuerza
una transición. Para una espera condicionada, usa `Exit()` y devuelve
`Plugin_Handled` desde `L4D2_OnHibernationEnter_Pre()` mientras dure el trabajo.

### Prueba manual de ciclo

`make test-api` compila `.build/tests/cycle.smx` fuera del ZIP. Cárgalo solo en
DEV vacío y sin reserva, con hibernación habilitada. El primer pulso inicia la
prueba. La sonda despierta por 5 segundos, amplía a 15, solicita 2 e intenta
dormir antes de tiempo. Revisa que `earlyEnter=0` y que `autoEnter` sea al menos
15 segundos. En el siguiente pulso comprueba `Exit()` y `Enter()` sin plazo.
Otros plugins pueden aplazar la entrada. Descarga la sonda al terminar.

## Prioridad del bloqueo con Confogl

Confogl pone `sb_all_bot_game` en `1` al iniciar un match y lo devuelve a `0`
al terminarlo. En el build 10097, ese cambio a `0` puede poner
`sv_hibernate_when_empty` en `1` y permitir que el motor intente hibernar si se
cumplen las demás condiciones.

Con la extensión cargada y `l4d2_hibernation_block 1`, la entrada queda vetada
antes de que el motor ejecute la transición, incluso con
`sv_hibernate_when_empty 1`. Confogl conserva el control de `sb_all_bot_game`.
Con `l4d2_hibernation_block 0`, el motor puede intentar hibernar y los plugins
pueden aplazar la entrada mediante `L4D2_OnHibernationEnter_Pre`.

## Protección de SourceTV

La opción `l4d2_hibernation_preserve_sourcetv 1` omite la desconexión del
cliente HLTV al entrar en hibernación. El motor sigue limpiando los bots de
juego y los plugins conservan su capacidad de vetar la entrada mientras
tengan trabajo pendiente. La opción actúa sobre el maestro que ya existe
cuando el servidor se duerme.

La extensión registra esta ConVar cuando puede verificar las instrucciones
de desconexión del build 10097. Si cambia ese punto, el log identifica el
fallo y la API de hibernación sigue disponible.

En compilaciones compatibles de SourceMod, la extensión también conserva el
slot HLTV durante la limpieza interna de clientes cuando el motor retuvo el
bot. SourceMod sigue notificando la entrada en hibernación y limpiando los
demás bots. Si las instrucciones del core cambian, la extensión avisa en
consola y sigue protegiendo el bot en el motor.

## Enlaces con el motor

En Linux x86, [el gamedata](../../addons/sourcemod/gamedata/l4d2_hibernation.games.txt)
selecciona las direcciones en `engine_srv.so`. La extensión compara cada una
con el símbolo esperado en el módulo cargado antes de usarla. Si falta una clave,
el selector no resuelve o apunta a otro símbolo, la consola identifica la clave
y el motivo con el prefijo `[L4D2-HIB]`.

| Clave de Signatures | Uso |
| --- | --- |
| `GameServer` | Obtener el objeto global `sv`. |
| `CGameServer::IsHibernating` | Consultar el estado. |
| `CGameServer::UpdateHibernationState` | Solicitar la evaluación de entrada. |
| `CBaseServer::GetReservationCookie` | Respetar una reserva activa. |
| `CGameServer::SetHibernating` | Interceptar cambios de estado. |
| `CDedicatedServerAPI::RunFrame` | Emitir pulsos durante el reposo. |
| `build_number` | Informar del número de build del motor, opcional. |
| `CBaseClient::IsHLTV` | Identificar al cliente de SourceTV, opcional. |

Las seis primeras claves son obligatorias. Los dos hooks principales se preparan
desactivados. Si falla su preparación o activación se revierte la carga. La
protección opcional de SourceTV comprueba además el offset
`CGameServer::HibernationBotDisconnect` y las instrucciones de desconexión.
Si falla, el resto de la extensión sigue disponible.

Si falta `build_number`, su dirección no coincide con el símbolo esperado o el
valor es cero o negativo, la consola avisa y la carga sigue sin ese dato.
La extensión solo llama a la función tras verificar su identidad. Un número
positivo distinto de 10097 también genera un aviso informativo.
Un nombre de símbolo puede mantenerse aunque cambie el comportamiento del motor.
Comprueba `sm exts list`, el veto, el despertar y el retorno al reposo antes de
usar una build nueva. `make test-native` usa dobles para simular versiones y
fallos de resolución.

## Validación en SRCDS

En SRCDS Linux x86, la versión 0.4.1 cargó con la clave `build_number`
ausente, con un selector sin resolver y con un selector que apuntaba a otro
símbolo. Sin la clave, la sonda completó el ciclo de despertar, mantenerse
activo durante al menos 15 segundos y volver a hibernar. Al retirar la clave
obligatoria `CGameServer::IsHibernating`, la carga falló con el nombre de la
clave. Al restaurar el gamedata original, la extensión volvió a cargar.

En Linux x86 con el motor 10097 se comprobó la carga y recarga de la ConVar,
el bloqueo manual antes del forward, el veto de un plugin y una transición
completa. La sonda recibió un aviso de entrada y uno de salida. El despertar
se provocó con `sv_hibernate_when_empty 0` mientras el bloqueo manual seguía
activo.

Con la política de reinicio del perfil apartada durante el ensayo, cambiar
`sb_all_bot_game` a `0` puso `sv_hibernate_when_empty` en `1`. SourceTV dejó
de emitir al hibernar y volvió al recargar el mapa después del despertar.

En Competitive DEV, con el mismo build, `c2m1_highway` y
`l4d2_hibernation_block 0`, BanSystem cerró la primera demo y el servidor
entró en hibernación con la protección en `1`. Al volver un jugador, el
grabador inició otra demo sin recargar el mapa. Las dos demos quedaron
cerradas con los ticks finales `795` y `919`.

En la segunda salida se puso la protección en `0`, y el grabador dejó de
estar disponible al hibernar. En esa primera revisión, SourceMod perdía el
slot HLTV durante la entrada con la protección activa. SourceTV Manager
conservaba el grabador y BanSystem completaba la segunda grabación.

Al repetir el ciclo con la protección del slot y SourceMod
`1.12.0.7230`, la sonda registró un slot HLTV antes de dormir, durante la
hibernación y después de despertar. BanSystem abrió una demo nueva y su
tick avanzó en el mismo `c2m1_highway`. Los manifiestos de ambas demos
quedaron en `closed`, con ticks finales `444` y `2118`. El PID y la
secuencia de inicio del mapa se mantuvieron durante el ciclo.

## Pulso durante el reposo

Desde 0.2.0, `L4D2_OnHibernationPulse()` se emite en el hilo del servidor
después de `CDedicatedServerAPI::RunFrame` si el motor continúa activo y
`CGameServer::IsHibernating` sigue siendo verdadero. El reloj monotónico
limita el aviso a uno por segundo. El primer aviso espera un segundo tras
la transición. Se omiten intervalos perdidos. La carga tardía durante el
reposo también recibe pulsos. El forward no despierta al motor ni adelanta
la simulación. Los consumidores deben evitar trabajo bloqueante y limitar
su propia cadencia de red.

El gamedata y el binario se instalan juntos. La firma Linux se resuelve por
símbolo, sin direcciones fijas.
