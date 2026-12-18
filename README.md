# Speech Shredder (VST3)

Tnie mowe na krotkie ziarna (domyslnie ~80 ms), tasuje je, wycina, powtarza,
odwraca i zmienia im wysokosc, tak ze zostaja nieczytelne fragmenty slow.

## Parametry
- Grain length: dlugosc ziarna (ponizej sylaby = niezrozumiale)
- Length random: losowosc dlugosci
- Scatter: jak daleko w przeszlosc losowane sa ziarna (tasowanie)
- Dropout / Reverse / Repeat: szansa wyciecia / odwrocenia / powtorzenia
- Pitch jitter: losowa zmiana wysokosci (+/- pol-tony)
- Mix, Seed (ten sam seed = ten sam wzor)

## Budowanie na Windows (bez instalowania czegokolwiek)
1. Wrzuc ten folder jako repozytorium na GitHub.
2. Zakladka Actions -> "Build VST3 (Windows)" -> Run workflow.
3. Pobierz artefakt SpeechShredder-VST3, skopiuj "Speech Shredder.vst3"
   do C:\Program Files\Common Files\VST3
4. Ableton Live 11+: Preferences -> Plug-ins -> Rescan. (Live 10 obsluguje tylko VST2.)

## Lokalnie (Visual Studio 2022 + CMake)
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SpeechShredder_VST3
