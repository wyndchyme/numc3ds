# Keyboard languages

Copy the language files you want into `sdmc:/Minecraft 3DS/keyboard/languages/`.
Keep `en_US.dict` for the default English keyboard. The game language selects the
regional keyboard set; the keyboard's language picker lists installed languages
from that set.

| Game language region | Keyboard languages | Files |
|---|---|---|
| US | English, Canadian French, Latin American Spanish, Brazilian Portuguese | `en_US.dict`, `fr.dict`, `es.dict`, `pt_BR.dict` |
| Europe | English, French, German, Italian, Spanish, Dutch, Portuguese, Russian | `en_GB.dict`, `fr.dict`, `de.dict`, `it.dict`, `es.dict`, `nl.dict`, `pt_PT.dict`, `ru.dict` |
| Japan | Japanese and English | `ja.wnn`, `en_US.dict` |

French and Spanish dictionaries are shared between regions; their key layouts
follow the selected firmware region. Alphabetic learning stays in
`Minecraft 3DS/keyboard/history/`; Japanese learning stays in
`Minecraft 3DS/keyboard/japanese.bin`.

The `.dict` files come from [HeliBoard commit
44ddb1ae06203857c490da75f9fa281a4e8b89cd](https://github.com/HeliBorg/HeliBoard/tree/44ddb1ae06203857c490da75f9fa281a4e8b89cd/app/src/main/assets/dicts).
`ja.wnn` packages the existing OpenWnn Japanese tables unchanged. Rebuild it with
`python scripts/Build-JapaneseDictionary.py`.
