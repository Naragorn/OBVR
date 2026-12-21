# OBVR 0.3.0 on Nexus Mods

Release draft for [the existing Oblivion page](https://www.nexusmods.com/oblivion/mods/56559?tab=description).
The author publishes it when the public download is ready.

On 2026-12-21 the [Files tab](https://www.nexusmods.com/oblivion/mods/56559?tab=files)
listed **OBVR 0.2.1** as its only main file. Its preview lacked `openvr_api.dll`.
GitHub had 0.2.2. The [pinned post](https://www.nexusmods.com/oblivion/mods/56559?tab=posts)
still directed motion controller players to Discord. Keep the installation advice
for the old file visible until 0.3.0 is downloadable.

## Fields for release day

| Field | What to use |
| --- | --- |
| Page | Keep **OBVR - TES4 Oblivion (2006) in VR**, under **Gameplay Effects and Changes**, with the existing author and gallery. |
| Mod and file version | `0.3.0` |
| Short description | First text in [Nexus copy](release-0.3.0-texts.md#nexus) |
| Full description | Paste all of [nexus-description.bbcode](nexus-description.bbcode) in BBCode view. |
| Main file | `OBVR 0.3.0` with the [verified archive](release-0.3.0-texts.md#package-checks) named `OBVR-0.3.0.zip`. Use the same zip as GitHub. |
| Main file description, changelog and pinned post | Copy each field separately from [Nexus copy](release-0.3.0-texts.md#nexus). Omit the field headings. |
| Mirror | [GitHub Releases](https://github.com/Naragorn/OBVR/releases) |

## Banner and formatting

The first line embeds the [illustrated banner](nexus/obvr-full-vr.jpg) from a
fixed GitHub commit. The image is 2172 × 724. It belongs in the description,
separate from gameplay screenshots and the mod archive. The description still
works if the reader blocks images. If Nexus hides the image in preview, upload
the JPEG to the mod's media and replace only the URL between `[img]` and `[/img]`.

The gold headings and turquoise labels are ordinary BBCode. The Download,
Discord and GitHub links sit below the title. Keep all three as text links.

Select **AI Media** for the illustration and page copy under the
[Nexus disclosure guidelines](https://help.nexusmods.com/article/180-ai-policy-changes-2026).
Keep the separate disclosure for the mod itself accurate. The note in the
credits covers only the text and illustration prepared here.

## Requirements

| Link | Note for players |
| --- | --- |
| [xOBSE](https://www.nexusmods.com/oblivion/mods/37952) | Required. Get [22.13 or newer](https://github.com/llde/xOBSE/releases/latest). |
| [SteamVR](https://store.steampowered.com/app/250820/SteamVR/) | Required. Start SteamVR before Oblivion. |
| [DXVK gplasync](https://gitlab.com/Ph42oN/dxvk-gplasync/-/releases) | Required on Windows. Use x32/d3d9.dll. Proton supplies DXVK on Linux. Both need the two lines in dxvk.conf. |
| [MenuQue v16b](https://www.nexusmods.com/oblivion/mods/32200) | Recommended for the headset menus. Simpler menus work without it. |

No official DLC is required. Leave OBNG, the five fixes and openvr_api.dll off the
list of separate downloads. They are in the archive.

## Credits and permissions

Keep the existing permissions and donation settings. The following references
cover the additions to the old description.

- [OBVR source](https://github.com/Naragorn/OBVR) and [GNU GPL v3](../LICENSE).
- OpenVR and miniz have their own licence files under `OBSE/Plugins`.
- OBNG 0.1.5, Engine Crash Fixes, FoliageAA, WaterAA, Oblivion Frame Fixes and
  Sep2026LoadingCrashFix each ship with a licence in the same folder.
- Samuel Sheppard arranged Jeremy Soule's *King and Country* for
  [Oblivion in Lofi](https://www.youtube.com/watch?v=tbZFTAjeZpg).
  The guide uses the recording with his permission. See `Music/OBVR/README.txt`.
- Joseph Sardin (BigSoundBank) and A Clock in the Kingdom provided the CC0 sounds
  credited in `OBSE/Plugins/OBVR_Sounds/README.txt`.

## Final checks

- [ ] Check the archive against `OBVR-0.3.0.sha256`. Keep the zip unchanged.
- [ ] Preview the description at desktop and mobile widths. Check the banner,
      headings, links, lists and the two separate lines inside the dxvk.conf block.
- [ ] Check the requirements, credits and download instructions for each platform.
- [ ] Make 0.3.0 the main download. Move 0.2.1 to old files once the replacement is visible.
- [ ] Check the public Files tab before announcing availability. Apply the summary,
      full description and changelog, then replace the text of the existing pinned post.
- [ ] Reopen the public description and confirm both download buttons lead to 0.3.0.

## Earlier changelog entries

These GitHub release notes predate Full VR. Keep any existing Nexus history.

> 0.2.2: fixed the picture splitting horizontally in interiors on headsets with a tall
> frame (a Varjo Aero report); the 32-bit openvr_api.dll now ships in the archive.
>
> 0.2.1: fixed the remaining sneak-eye fragment displayed in the Oblivion main menu.
>
> 0.2.0: rendering fixes and MenuQue settings. Fixed foliage orientation and
> visibility issues when looking around. Improved water reflections so they remain
> stable during headset movement while preserving animated waves. Moved OBVR's
> in-game settings to MenuQue. Disabled Full VR selection and marked it "Under
> construction". Fixed the sneak icon appearing in the main menu. Fixed main-menu
> recentering not carrying over when loading a save. Fixed water reflections and
> stereo player rendering after toggling reflections off and on in-game.
>
> 0.1.3: the game's antialiasing no longer stops the headset at the first world frame.
>
> 0.1.2: fixes the first outside report (Quest 3 through Air Link): the cinema picture
> for menus and loading screens reached past the eye texture on lenses whose view axis
> sits far off centre, the copy was refused, and the headset fell to SteamVR's loading
> view for the session as soon as the world appeared. The picture now shrinks to fit
> both eyes, and a failed copy shows the plain picture instead of stopping.
>
> 0.1.1: defaults now match the tested settings. Crosshair on, shown in third person as
> well, in both views only while it is of use; EyeSeparationScale 1.0.
>
> 0.1.0: first public test build.
