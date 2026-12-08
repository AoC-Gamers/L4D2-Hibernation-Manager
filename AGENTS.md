# L4D2 Hibernation Manager

Usa el Makefile raíz para dependencias, compilación, pruebas y empaquetado.
La rama predeterminada es `main`. El trabajo se integra primero en `develop`.
La extensión tiene una API pública SourcePawn en addons/sourcemod/scripting/include.
Consulta docs/api/README.md antes de cambiar el orden o los retornos de los forwards.

Conserva el comportamiento nativo del motor al despertar y verifica la identidad
del build antes de habilitar el hook. Los SDK, ejecutables de Valve y resultados
locales quedan fuera de Git. Distingue validación del ZIP, tests de política y
pruebas en SRCDS. Publicar e instalar en servidores son operaciones separadas.
