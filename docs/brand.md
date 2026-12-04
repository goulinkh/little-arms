# Brand

The icon is Rexie, Rex's default app icon, recoloured so this client is easy to tell apart from Superlogical's. The bright tile is turned near-black, and the original rainbow only shows as a halo behind Rexie and a thin rim around the edge. Rexie's head, eye and mouth keep their colours.

The artwork is Superlogical's. Keep the "unofficial, not affiliated with Superlogical" wording wherever the icon appears, in the app, the README and store listings.

<img alt="App icon" src="../packaging/icons/rex-community.png" width="128">

## Files

| File | Use it for |
| --- | --- |
| `packaging/icons/rex-community.png` | The app icon at 512 px. Installed as the hicolor `rex-community` icon, used as the window icon and on the welcome, About and Server screens. |
| `packaging/icons/rex-community-<size>.png` | The same icon at 16, 24, 32, 48, 64, 128 and 256 px for the hicolor sizes. |

## Rebuilding

The PNGs are generated; don't edit them by hand.

```sh
sh scripts/build-icons.sh             # downloads Rexie from the App Store, then builds
sh scripts/build-icons.sh icon.png    # builds from a 1024 px copy you already have
```

It needs ImageMagick 7. The script explains each step: rounding the square store image into a tile, masking the tile by saturation, darkening it, then letting the original colours back through a halo behind the head, the rim and the face.
