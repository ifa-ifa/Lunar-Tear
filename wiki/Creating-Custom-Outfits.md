# Creating custom outfits

This guide tells you how to make a mod that can add a selectable outfit to the games options. This allows you to swap between modded outfits using the games built in wardrobe menu. 

**If all you want is just a simple model swap mod that overwrites the vanilla models, you don't need this guide.**

This guide assumes you already know how to build a model swap mod.

Right now only works for boy, adult and kaine. Not emil.



Versions used:
```
Blender 5.1.2
Replicant2Blender 0.15.0
Unsealed Verses 1.0.9
Lunar Tear 1.3.0
```

## Step 1

Import both the gameplay and cutscene meshes into blender using Replicant2Blender. For adult nier, thats nier020 (cutscene) and nier025 (gameplay). For young nier, its nier010 (cutscene) and nier013 (gameplay). For Kaine, `chara/npc/kaine/kaine010` (cutscene) and `chara/player/kaine/kaine015` (gameplay). (For kaine, these outfits should work in all scenarios, including when playing as her)

## Step 2

Make changes as desired

## Step 3

The purpose of steps 3-6 is to ensure that your modded assets arnt going to overwrite the games base ones.

In the scene explorer, rename the mesh collections to something unique to your mod, but keep the original number on the end so you can tell the two models apart. For an adult nier mod youd rename `msh_nier025` and `msh_nier020` to someting like `msh_niertest025` and `msh_niertest020`.

## Step 4

For every material, change the folder name in the `PACK Path` to the same name you used for that model. In my example, ill change the folder name for each material from `chara/player/nier/nier025/mtl_nier025_silver_mt` to `chara/player/nier/niertest025/mtl_nier025_silver_mt`. Do that for every material in both models. Note that i didn't change the actual name of the material file, only the folder. Simpler.

## Step 5

Now the texture paths. Instead of doing each one individually, it may be better to on the Output pane, go to the texture export section, then for both the cutscene model and the gameplay model texture packs click the pencil icon on the name and then rename the folder just like you did for materials. That will rename it globally.

_If you know what you are doing, you can probably deduplicate these textures, but this guide is designed to have as few points of failure as possible so maybe don't worry about it for now._

## Step 6

Export using the manual export. Don't use the archive export, or you will just have to extract them from the arcs.

Put each models files in their own folder, in a copy of the games folder structure. The material and texture file names stay the same, only the folder is new. Your probably want something like this

```
assets
└───chara
    └───player
        └───nier
            ├───niertest020
            │       msh_niertest020
            │       mtl_nier020_body1_mt
            │       mtl_nier020_body2_mt
            │       mtl_nier020_eyelashes_mt
            │       mtl_nier020_eyeshadow_mt
            │       mtl_nier020_eye_left_mt
            │       mtl_nier020_eye_right_mt
            │       mtl_nier020_face_mt
            │       mtl_nier020_fur_mt
            │       mtl_nier020_hair2_mt
            │       mtl_nier020_hair3_mt
            │       mtl_nier020_hair_mt
            │       mtl_nier020_oral_mt
            │       mtl_nier020_silver_mt
            │       tex_nier020
            │
            └───niertest025
                    msh_niertest025
                    mtl_nier025_body1_mt
                    mtl_nier025_body2_mt
                    mtl_nier025_eyelashes_mt
                    mtl_nier025_eyeshadow_mt
                    mtl_nier025_eye_left_mt
                    mtl_nier025_eye_right_mt
                    mtl_nier025_face_mt
                    mtl_nier025_fur_mt
                    mtl_nier025_hair2_mt
                    mtl_nier025_hair3_mt
                    mtl_nier025_hair_mt
                    mtl_nier025_oral_mt
                    mtl_nier025_silver_mt
                    tex_nier025
```

## Step 7

This is the worst step. But its not as bad as it looks, most of this stuff is always the same.

Generate the asset files. These are what point the game to your model when your outfit is selected. They are made for you by UnsealedVerses.exe (found on the github releases page). 

Open a terminal window inside your mod folder, where your assets folder is. Then run the command to generate the assets.

For Adult Nier, the command you want to run will probably look something like this
```
UnsealedVerses.exe create-costume-asset niertest chara/player/nier/niertest025/msh_niertest025 motion/player/nier/mot_nier025 assets old_resource/chara/nier020_mdvl "C:/path/to/game/assets/snow/chara/parts/parts_nier020_model" motion/player/nier/mot_nier020 chara/player/nier/niertest020/msh_niertest020
```

For Young Nier, its probably something like this:
```
UnsealedVerses.exe create-costume-asset niertest chara/player/nier/niertest013/msh_niertest013 motion/player/nier/mot_nier013 assets old_resource/chara/nier010_mdvl "C:/path/to/game/assets/snow/chara/parts/parts_nier010_model" motion/player/nier/mot_nier010 chara/player/nier/niertest010/msh_niertest010
```

For Kaine, its probably something like this:
```
UnsealedVerses.exe create-costume-asset kainetest chara/player/kaine/kainetest015/msh_kainetest015 motion/player/kaine/mot_kaine015 assets old_resource/chara/kaine010_mdvl "C:/path/to/game/assets/snow/chara/parts/parts_kaine010_model" motion/npc/mot_kaine010 chara/npc/kaine/kainetest010/msh_kainetest010 param/enemy/snow_data_expression_param/snow_data_expression_kaine015_param
```

The arguments in order are:

1. a name for your outfit. This is not the folder names from step 3, it is its own name. In this example, `niertest`
2. the gameplay mesh, path within your assets folder
3. the vanilla gameplay motion (mot_nier025 for adult nier)
4. your mods assets folder. The new files are put in here
5. the cutscene models MDVL file (old_resource/chara/nier020_mdvl for adult nier)
6. the vanilla cutscene parts file from your game assets dump (parts_nier020_model for adult nier). We need to copy the TIML data from this into our new file, so we need to a full, real path, not just a vfs path!!!
7. the vanilla cutscene motion (mot_nier020 for adult nier)
8. the cutscene mesh, path within your assets folder
9. (optional, only for Kaine) `param/enemy/snow_data_expression_param/snow_data_expression_kaine015_param`. Every playable Kaine model imports this


It adds these files to your assets folder:

```
assets
└───snow
    └───chara
        │   niertest
        │   niertest_cs
        │
        └───parts
                parts_niertest025_model
                parts_niertest025_cs_model
```

Now archive it up like usual: `UnsealedVerses.exe archive myoutfitmod.arc assets --index info.arc --load-type 1`

You don't need the assets folder anymore. Its harmless to keep it but best to not include it when uploading your mod to save storage. You can always extract the loose assets from the arc using UnsealedVerses again.

## Step 8

Now we need to let Lunar Tear know about all this. Create a json file like so:

niertest.json
```
{
    "display_name": "My Outfit",
    "asset_name": "niertest",
    "character": "adult"
}
```

character can be `boy`, `adult`, `kaine`, `emil`. Note the `asset_name` field. It has to be the same as argument 1 in step 7.


## Step 9

Put the json in an `outfits` folder and assemble the mod like this:

```
niertest
│   info.arc
│   myoutfitmod.arc
│
└───outfits
        niertest.json
```

Now you should be able to use that as a Lunar Tear mod

Does this corrupt save if you delete the mod or uninstall Lunar Tear? No, same as weapons. Which modded outfit is selected is stored in a seperate file in the LunarTear/Gamedata folder, not the save. If you delete the mod (or Lunar Tear) while the outfit is worn, the character goes back to the standard outfit.
