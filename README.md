# L4D2 Hibernation Manager

Extensión de SourceMod que permite aplazar la entrada en hibernación de un
servidor dedicado de Left 4 Dead 2 y avisa a los plugins antes y después del
cambio de estado.

Requiere **Linux x86, SourceMod 1.12 y Metamod:Source 1.12**. La build 10097
es la referencia de prueba. Desde 0.4.1, `build_number` es opcional y solo se
usa para diagnóstico. La carga depende de las
[comprobaciones del motor](docs/api/README.md#enlaces-con-el-motor).
Tras actualizar L4D2, comprueba la carga y las transiciones en un servidor de pruebas.

## Compilación

Se requiere GNU Make, GCC/G++ con multilib x86, Git y Python 3.
La ruta de dependencias predeterminada es `.deps/exts-linux/`. Usa
`DEPS_DIR` para reutilizar los mismos SDK desde otra carpeta.

```sh
make deps-exts-linux
make deps-smx
make release-linux
make validate-artifact-linux
make test-ci
```

La salida local es `dist/release/l4d2-hibernation-manager-linux.zip`.
GitHub Actions usa el runner `L4D2_EXT_LINUX_RUNNER` para compilar y validar
el paquete Linux x86. Cada push a una de estas ramas publica el ZIP validado
en la misma ejecución.

| Rama | Canal | ZIP | Tipo |
| --- | --- | --- | --- |
| `main` | [Latest](https://github.com/AoC-Gamers/L4D2-Hibernation-Manager/releases/tag/channel/latest) | `l4d2-hibernation-manager-latest-linux.zip` | Estable |
| `develop` | [Develop](https://github.com/AoC-Gamers/L4D2-Hibernation-Manager/releases/tag/channel/develop) | `l4d2-hibernation-manager-linux.zip` | Prelanzamiento |

Las solicitudes de cambio y las ejecuciones manuales validan el paquete sin publicar.

## Uso en un servidor de pruebas

Extrae el árbol `addons/` en `left4dead2/`. SourceMod carga la extensión al
iniciar mediante el archivo `.autoload` del ZIP. Usa `l4d2_hibernation_block 1`
para impedir nuevas entradas en hibernación y `0` para permitir la evaluación
normal. Consulta la [API y el orden del flujo](docs/api/README.md).

Desde 0.3.0, los plugins pueden solicitar la entrada con `L4D2_Hibernation_Enter()`
y despertar con `L4D2_Hibernation_Exit(seconds)`. Actualiza juntos el binario, el
gamedata y el include.

El motor conserva la decisión de cuándo intentar dormir y cómo despertar.
`sv_hibernate_when_empty` y `sb_all_bot_game` siguen
formando parte de la política del juego.

## Caché local de SourceMod en Linux

`make deps-smx` comparte los paquetes por SHA-256 en
`${XDG_CACHE_HOME:-$HOME/.cache}/sourcemod`.
El paquete se verifica contra el SHA-256 fijado por el proyecto.

Para cambiar de ubicación, define `SMX_CACHE_DIR` con una ruta absoluta
externa al proyecto. Usa `make deps-smx SMX_CACHE_DIR=off` para seguir
el flujo anterior. La caché local no participa en CI.
