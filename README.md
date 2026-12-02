# ElDewrito Learning Bots

Proyecto para que los bots de **ElDewrito 0.7.1** (offline, en tu PC) ajusten su dificultad y parámetros **de forma progresiva** entre partidas.

No es magia: no reemplaza la IA interna de Halo Online con una red neuronal entrenada desde cero. Lo que hace es:

1. **Leer** señales del juego (kills, deaths, distancia, error de puntería, etc.).
2. **Enviar** esas señales a un entrenador en Python por TCP loopback.
3. **Aprender** con Elo + búsqueda evolutiva de parámetros (genomas).
4. **Escribir** los parámetros resultantes de vuelta en el proceso del juego.

El aprendizaje persiste en `python/bots.sqlite3`, así que los bots "recuerdan" entre sesiones.

## Estructura

```
eldewrito-learning-bots/
├── python/
│   ├── trainer.py       # Servidor: recibe estados, devuelve parámetros
│   ├── learner.py       # Elo + evolución de genomas
│   ├── db.py            # SQLite: ratings, genomas, fitness, eventos
│   ├── protocol.py      # Structs binarios compartidos con la DLL
│   └── simulate.py      # Cliente falso para probar sin el juego
├── dll/
│   ├── src/
│   │   ├── main.cpp     # DllMain mínimo (no hace nada bajo loader lock)
│   │   ├── agent.cpp    # Bucle: leer memoria -> IPC -> escribir memoria
│   │   ├── ipc.cpp/h    # Cliente TCP (winsock)
│   │   ├── config.cpp/h # Lee offsets.ini
│   │   ├── memory.h     # Read/WriteProcessMemory helpers
│   │   └── protocol.h   # Structs binarios compartidos con Python
│   ├── CMakeLists.txt
│   └── offsets.ini.template
├── tools/
│   ├── injector.cpp     # Inyector LoadLibraryW + StartAgent (x86)
│   └── CMakeLists.txt
└── scripts/
    ├── build.ps1        # Compila DLL + inyector (Win32)
    └── run.ps1          # Lanza trainer e inyecta
```

## Requisitos

- Windows (ElDewrito corre en Windows).
- **Python 3.10+** (solo stdlib, sin paquetes externos).
- **Visual Studio** con "Desktop development with C++" y toolset x86, o Build Tools.
- **CMake 3.20+**.
- ElDewrito 0.7.1 instalado y funcionando offline.

## Paso 1: probar sin el juego

Esto valida que el bucle de aprendizaje funciona antes de tocar memoria del juego.

Terminal 1:

```powershell
cd eldewrito-learning-bots\python
python trainer.py --bots 4
```

Terminal 2:

```powershell
cd eldewrito-learning-bots\python
python simulate.py --ticks 1000
```

Deberías ver líneas como:

```
[bot 0] gen   0  rating   1024  fitness     12.5
[sim] t=  99.0s  K/D=8/5  skill=0.140  jitter=0.512  aggr=0.344  gen=4
```

La base de datos `bots.sqlite3` se crea automáticamente. Para inspeccionarla:

```powershell
python -c "import sqlite3; c=sqlite3.connect('bots.sqlite3'); print(c.execute('select * from bots').fetchall())"
```

## Paso 2: compilar la DLL y el inyector

> **Importante:** `eldorado.exe` es un proceso de **32 bits**. Compila todo como **Win32/x86**. Si compilas en x64, la inyección fallará.

```powershell
cd eldewrito-learning-bots
.\scripts\build.ps1
```

Artefactos generados:

- `dll\build\Release\eldorado_bots.dll`
- `tools\build\Release\injector.exe`

## Paso 3: configurar offsets

1. Copia `dll\offsets.ini.template` junto a `eldorado_bots.dll`.
2. Renómbralo a `offsets.ini`.
3. Rellena los offsets con **Cheat Engine** / **x64dbg** (x86).

Mientras los offsets estén en `0`, la DLL usa valores neutros y **no escribe nada** en memoria. Eso significa que puedes inyectarla de forma segura para comprobar que conecta con el trainer, aunque todavía no lea el estado real del juego.

### Qué buscar en Cheat Engine

| Campo | Cómo encontrarlo |
|---|---|
| `state.posX/Y/Z` | Escanea float, muévete, filtra por cambio. Repite para el bot. |
| `state.botHealth` | Escanea float 100, recibe daño, filtra "decreased". |
| `state.kills/deaths` | Escanea 4 bytes, mata/muere, filtra por valor exacto. |
| `state.stride` | Encuentra el mismo campo en el bot 2, resta direcciones. |
| `params.*` | Solo si encuentras los parámetros internos de IA; si no, déjalos en 0. |

Guarda tu tabla de CE (`.CT`) para no repetir el trabajo cuando reinicies.

## Paso 4: ejecutar con ElDewrito

1. Arranca ElDewrito y entra en una partida offline con bots.
2. En una terminal:

```powershell
cd eldewrito-learning-bots\python
python trainer.py --bots 4
```

3. En otra terminal (como Administrador si hace falta):

```powershell
cd eldewrito-learning-bots
.\tools\build\Release\injector.exe eldorado.exe .\dll\build\Release\eldorado_bots.dll
```

O usa el script:

```powershell
.\scripts\run.ps1 -GameExe eldorado.exe -Bots 4
```

## Cómo funciona el aprendizaje

- Cada bot tiene una **población de genomas** (8 por defecto). Cada genoma son 7 parámetros normalizados: `aim_jitter`, `reaction_delay`, `strafe_period`, `aggression`, `preferred_dist`, `grenade_bias`, `aim_lead`.
- Cada ~`window` observaciones (200 por defecto, ~20 s a 10 Hz) se evalúa el fitness del genoma activo.
- Se conservan las mejores élites, se cruzan y mutan para formar la siguiente generación.
- El **rating Elo** sube con kills y baja con deaths; el `skill` derivado aprieta la puntería y acelera la reacción de forma gradual.
- Todo se guarda en SQLite: al reiniciar, el bot continúa desde su última generación.

## Seguridad y límites

- **Solo offline.** No uses esto en servidores con otros jugadores.
- **La DLL no hace hooks por defecto.** Solo lee/escribe direcciones que tú configures. Empieza con offsets a cero.
- **Offsets frágiles.** Una actualización de ElDewrito puede moverlos. Vuelve a escanear.
- **Si no encuentras los parámetros internos de la IA**, todavía puedes usar la parte Python+SQLite para llevar el rating/Elo y decidir tú mismo el `bot_difficulty` desde un mod Lua o desde la consola.
- **No inyectes DLLs de terceros** que no hayas compilado tú mismo.

## Próximos pasos razonables

- Añadir un export `GetLastParams` para que un mod Lua lea los parámetros por FFI/shared memory.
- Registrar un heatmap de posiciones del jugador por mapa (tabla nueva en SQLite).
- Reemplazar la evolución simple por CMA-ES si quieres convergencia más fina.
- Añadir un pequeño panel web local que lea `bots.sqlite3` y grafique rating/fitness.
