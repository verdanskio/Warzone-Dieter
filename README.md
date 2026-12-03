# Dieter 1.0.0 voor Windows

Dit is een ontwikkelversie van de Windows-starter. Verdansk met 125 bots is nog niet speelbaar. In de lokale test startte een lobby met 126 plaatsen en werden ten minste 25 botspawns geregistreerd. De engine stopte tijdens het laden met DEV ERROR 5225.

De starter verwacht een lokaal opgebouwd, compatibel Dieter.data naast Dieter.exe. De starter kan zonder dit bestand geen spel starten. De repository bevat alleen de starter en de bijbehorende broncode. De Windows-job begrenst het CPU-gebruik van het spel tot 90%.

De starter bouwen met LLVM-MinGW vanuit deze map:

```sh
x86_64-w64-mingw32-clang -Os -municode -mwindows -static start-wzm-70.c -o Dieter.exe -luser32
```

De [browserpreview](https://verdanskio.github.io/Warzone-Dieter/) wordt na iedere push op main getest en gepubliceerd via GitHub Actions. De preview test de adresvertaling in WebAssembly. De Windows-release wordt apart uitgebracht.
