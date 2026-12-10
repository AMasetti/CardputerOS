# MP3 Player

Reproductor de MP3 estilo iPod: artistas, discos, temas y playlists por tags ID3, con tapas y barra de avance.

## Permisos
- `audio_out`: reproducción
- `sd`: lee /music y guarda playlists

## Teclas
- `;` `.`: arriba/abajo (mantener acelera)
- Enter / `/`: entrar o reproducir; Esc (`` ` ``): volver (Del solo borra texto); `h` menú principal
- Espacio play/pausa, Tab Now Playing, `-` `=` volumen, `n` `p` siguiente/anterior
- `s` shuffle, `r` repeat, `a` agregar a playlist
- Now Playing: `,` `/` anterior/siguiente (mantener: retroceder/adelantar)

Salir al launcher: Fn + `` ` `` (lo maneja el OS).

## Recursos
Stack: 8192 bytes. Versión actual: 0.2.6 (ver `CHANGELOG.md`).

## Notas
La biblioteca debe caber en RAM (ver CHANGELOG 0.2.6): bibliotecas enormes pueden quedar truncadas.
