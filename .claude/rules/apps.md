---
paths:
  - "apps/**"
---
# Apps

- Arduino/M5Cardputer; hardware solo por headers del SDK. Sin `std::string` ni librerías nuevas sin necesidad.
- `app.json`: permisos mínimos, `stack` explícito, `version` semver. No pedir un permiso que no se usa.
- Todo cambio en `src/` => subir `version` + línea en `CHANGELOG.md` (el push a master publica la versión sin release).
- No reservar RAM sin tope (el ELF vive en RAM compartida): buffers de tamaño fijo, declarar el consumo en el README.
- Un `new` fallido termina la app con -5, no crashea: igual, chequear punteros nulos de la ABI.
- No tocar `os/` ni `sdk/` desde una tarea de app salvo error real de ABI (avisar al usuario).
- Apps con lógica propia llevan `apps/<name>/CLAUDE.md` (≤20 líneas).
