# Watch Face Studio

Offline-first browser-based Watch Face Studio frontend.

## Project contents

- `index.html` — application entry point
- `web/` — JavaScript and CSS application files
- `.vscode/extensions.json` — optional VS Code extension recommendation

## Run locally

This project does not currently require Node.js, npm, a bundler, or a build step.

1. Open this repository folder in Visual Studio Code.
2. Install the recommended **Live Server** extension when prompted.
3. Right-click `index.html` and choose **Open with Live Server**.

You can also serve the repository root with any static HTTP server.

Some preview fonts are loaded from Google Fonts, so those fonts require an internet connection. Browser storage (localStorage and IndexedDB) is used for saved designs and locally stored assets.

## Notes

- The frontend source is kept in plain HTML, CSS, and JavaScript.
- No PlatformIO, ESP32 firmware source, or C++ dependencies are included in this repository.
- The interface still contains device-connection and WFS transfer code; those features require a compatible device and protocol implementation to work.
