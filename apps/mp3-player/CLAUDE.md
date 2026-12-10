# mp3-player (0.2.x) — contexto
- Menús estilo iPod; biblioteca por tags ID3 en /music; playlists; carátulas. Perms: audio_out, sd. RAM justa: la biblioteca debe caber ("fit in RAM", 0.2.6): no agregar buffers sin tope.
- Archivos: `main.cpp` (UI/teclas, 1.3k líneas), `library.cpp` (escaneo/tags), `player.cpp`, `playlists.cpp`, `art.cpp`, `util.h`.
- Teclas: ;. arriba/abajo, Enter entrar, Esc (`` ` ``) volver, h menú, space play/pausa, tab Now Playing, -/= volumen. Sin host tests: cambios en library/playlists conviene extraer a *_core.h.
- Ojo: nombres FAT en UTF-8 (OS 0.9.3); ignorar "._" de macOS.
