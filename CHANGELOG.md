# Changelog

## [Unreleased]

### Desarrollo

- En Linux local, `make deps-smx` reutiliza paquetes de SourceMod de la caché compartida tras verificar el SHA-256 fijado por el proyecto. La opción `SMX_CACHE_DIR=off` permite omitir la caché.

### Añadido

- Nativas `L4D2_Hibernation_Enter()` y `L4D2_Hibernation_Exit(seconds)` con plazo mínimo despierto y consulta en `IsBlocked()`.

- Bloqueo manual y veto de plugins antes de que L4D2 entre en hibernación.
- Forwards de entrada y salida y natives de consulta del estado.
- Compilación y ZIP local para Linux x86 con el perfil inicial del motor 10097.
- CI de Linux con prueba de transiciones, compilación de la API pública y validación del ZIP.
- Paquete Linux x86 con carga automática en SourceMod en los canales Latest y Develop.
- Protección opcional del cliente maestro de SourceTV durante la hibernación, controlada por `l4d2_hibernation_preserve_sourcetv`.

### Cambiado

- La extensión verifica los símbolos y hooks necesarios antes de cargar. El número de build es opcional y solo se usa para diagnóstico.

### Corregido

- La ConVar de bloqueo se registra en cada carga y vuelve a su valor predeterminado al recargar la extensión.
- Conserva el slot HLTV registrado en versiones compatibles de SourceMod cuando la protección de SourceTV mantiene el bot en el motor.
