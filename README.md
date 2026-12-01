# Riftline

Battle royale de héroes **original** para móvil (Android) hecho con **Unreal Engine 5.8.4**.
Inspirado en el género, sin copiar personajes, mapas, arte ni nombres de ningún juego existente.

## Principios
- **Sin pases ni compras.** Todo se desbloquea jugando o está disponible desde el inicio.
- **Servidores propios.** Cualquiera puede alojar una partida (en su PC o un servidor dedicado) y sus amigos se conectan por IP.
- **Solitario, dúos o tríos.** Quien aloja elige el tamaño de escuadra (1, 2 o 3).

## Etapas
| # | Etapa | Estado |
|---|-------|--------|
| 1 | Movimiento (sprint, deslizamiento, trepar, subir bordes), armas hitscan, vida/escudo, HUD y controles táctiles | Código escrito, pendiente de compilar |
| 2 | Multijugador: servidor propio y conexión por IP | Pendiente |
| 3 | Battle royale: escuadras 1/2/3, salto inicial, anillo, botín, derribos y reaparición | Pendiente |
| 4 | Leyendas originales con habilidades y primer mapa | Pendiente |

## Estructura
- `Riftline/` — proyecto de Unreal (`Riftline.uproject`).
- `Riftline/Source/Riftline/` — código C++ del juego.
  - `RLCharacterMovementComponent` — movimiento con predicción de red.
  - `RLCharacter` — jugador en primera persona, entrada, armas y cámara.
  - `RLWeapon`, `RLWeaponData` — armas hitscan validadas por el servidor.
  - `RLHealthComponent` — vida y escudo replicados.
  - `RLPlayerController`, `RLHUD` — controles táctiles y HUD.
  - `RLTargetDummy`, `RLGameMode` — campo de práctica.

## Modelos 3D (provisionales)
Generados con Tripo AI desde la cuenta del proyecto, con diseños originales:
- `SK_Recruit`: personaje con esqueleto (auto-rig Mixamo de Tripo).
- `SM_KestrelAR`, `SM_AnvilSG`, `SM_WaspSMG`: armas remalladas a ~10k polígonos, texturas 2K.

Flujo: exportar FBX a `Riftline/RawAssets/Tripo/<Nombre>/` y ejecutar en orden
`Scripts/import_tripo_models.py` → `Scripts/setup_tripo_materials.py` (material PBR `M_RLTripoPBR`).

## Puntería
Sin dispersión aleatoria: las balas van al centro de la mira. Cada arma tiene un patrón de retroceso fijo
(vertical + deriva lateral) que se reinicia al dejar de disparar; la mira se recupera sola al soltar el gatillo.

## Controles (PC)
WASD mover · Ratón mirar · Shift correr · Ctrl/C agacharse (corriendo = deslizarse) · Espacio saltar (mantener contra una pared = trepar) · Clic izq. disparar · Clic der. apuntar · R recargar · 1/2/3 o rueda cambiar arma.
En PC se pueden probar los controles táctiles con la consola: `rl.TouchUI 1`.

## Compilar
```powershell
& "D:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" RiftlineEditor Win64 Development "-Project=$PWD\Riftline\Riftline.uproject" -WaitMutex
```
