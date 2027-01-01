# The logo

A stamp lifted off the speckle it has printed. Chosen by David, 2027-01-01.

Flat faces with open gaps between them: no gradients, shadows, outlines or tile behind. It is the same on light
and dark ground. MatterSense's and GridForge's logos belong to the same family, and MatterSense's blues are these.

The speckles are always white, never holes to what lies behind. There are two drawings:

- `patternfab.svg`, with five speckles.
- `patternfab-small.svg`, for 48 pixels and less, with three smaller ones: five hide the sheet they are on.

| Color | Value |
|---|---|
| Blue, the printed sheet | `#3fa0dc` |
| Green | `#5fb55c` |
| Light green | `#9fc63d` |
| Yellow | `#f9b748` |
| Orange | `#e46b3f` |
| Red | `#c94149` |

To change it, edit `tools/make-logo.py`, then:

```bash
tools/make-logo.py                                      # both drawings, the originals of all the others
tools/make-icons.py                                     # the window, Windows, the Mac and its disk image
cp packaging/patternfab.svg packaging/patternfab-small.svg docs/assets/     # the web page
```
