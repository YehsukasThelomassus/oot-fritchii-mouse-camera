# Security and safe installation

## Reporting a vulnerability

Please report security-sensitive problems privately using this repository's **Security → Report a vulnerability** option, if available. If private reporting is not enabled, do not post exploit details, credentials, or personal data in a public issue; wait until a private contact route is available. There is no guaranteed response time.

For ordinary non-security bugs, use the Issues tab. Include the helper version, emulator version and operating system. Review logs and configuration excerpts before sharing them; remove personal file paths, account details and other sensitive information. Never attach game files, firmware, keys or other material you are not entitled to distribute.

## Download verification

Obtain the release archive from this repository's [Releases page](https://github.com/YehsukasThelomassus/oot-fritchii-mouse-camera/releases). Before extracting it, compute its SHA-256 hash in PowerShell, replacing the example filename with the actual downloaded file:

```powershell
Get-FileHash -LiteralPath ".\oot-mouse-camera-v1.2.zip" -Algorithm SHA256
```

Compare the resulting hash with the SHA-256 digest shown for the corresponding asset on GitHub (if available). If they differ, do not run the file. A matching digest verifies the downloaded bytes against GitHub's published digest; it does not independently establish the identity of the publisher, prove that a binary is safe, or replace a review of the source.

The repository includes build instructions for users who prefer to build the helper from source. Keep Windows security protections enabled. Do not ignore unexpected warnings or grant administrator permissions just to install or run the helper; the optional FPS display may require appropriate performance-monitoring permissions as described in the README.

Back up your emulator configuration before changing it, close the emulator before applying the configuration script, and never run two input helpers that control the same emulator simultaneously.
