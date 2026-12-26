# Modesty - GTA VI Censorship Mod

<img width="1280" height="720" alt="image" src="https://github.com/user-attachments/assets/2a4e4eda-0737-4725-b9cd-b2565a9936aa" />


**v0.23 | GTA VI story mode | Windows x64 | ViceHook 0.16.0**

Modesty draws a blur or censorship bars over nudists, club dancers and female characters in GTA VI story mode. The three groups have separate settings, so Lucia can be left alone while other women stay blurred.

## Installation

1. Install [ViceHook](https://github.com/0x000NULL/vicehook) separately and enable its overlay.
2. Download the [release ZIP](https://github.com/KingofKFCJamal/Modesty-GTA6/releases/latest) and copy Modesty.asi and Modesty.ini into the mods folder beside ViceHook.dll. Keep your existing INI when upgrading.

## Settings

Three keys in Modesty.ini accept `blur`, `bars` or `none`.

| Key | Applies to |
| --- | --- |
| State | Nudists and the dancers at the strip club and Nine1Nine. |
| Women | All other female pedestrians. |
| Lucia | Lucia, including when playable. |

`Lower` is how much further each bar reaches down, in percent of the mask (0 to 50, 0 by default). Raise it if a bar still ends above what it should cover. `Debug=1` outlines each mask and marks the bones the bars are placed from, for adjusting them from a picture.

## Controls

| Key | Action |
| --- | --- |
| [ | Cycle INI settings, blur, off and bars. |
| ] | Hold for full-screen cover while the game is focused. |
| Insert | Reload plugins after changing settings. |

Nothing is drawn on the pause menu or the map. Blur never falls back to bars, and a mask that would overlap another app's window is skipped. In bars mode the lower bar also reaches the body's projected feet, so camera pitch and yaw extend the covered area. A mask is not drawn across a wall, door or other solid map object between the camera and the body: the chest and hips are checked separately, at several points across each part, so a pole or small prop in front of one point does not hide someone in view, and glass or see-through surfaces do not count as walls.

## Building and testing

Run build.cmd with Visual Studio x64 C++ tools to run the tests and build build/Modesty.asi against the ViceHook SDK. Set VICEHOOK_SDK to the SDK folder if it is not beside this project. See the [notes](README.txt) for how detection and blur behave.

This is a screen overlay, not a model change. Coverage depends on the scene, and fast camera turns can briefly outrun the masks. There is no guarantee of complete coverage.

## Image Dump

<img width="2560" height="1440" alt="vodka_xdkxACtc1s" src="https://github.com/user-attachments/assets/8232b90c-5fa4-4aae-be1a-ad62d459dbff" />
<img width="2560" height="1440" alt="vodka_FTNXm5ZUuZ" src="https://github.com/user-attachments/assets/18fa6dc6-b924-45eb-971e-e86109ee1b64" />
