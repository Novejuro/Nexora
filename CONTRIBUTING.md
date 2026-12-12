# Contributing

Nexora is an early-stage project maintained by one person. Feedback and contributions are welcome. Check the current implementation and open an issue before starting a large feature or proposing an architectural change. Review and response times may vary.

Use [GitHub Issues](https://github.com/Novejuro/Nexora/issues) to report bugs or discuss feature proposals. Follow [SECURITY.md](SECURITY.md) for private vulnerability reports.

## Development setup

Follow the [project status](README.md#project-status) and [build instructions](README.md#build) for your checkout. The build requires the Slint project files and both initialized submodules. The instructions include compiler selection for a clean build and for an existing GCC checkout.

There is no Nexora application test suite yet. Build the application target before submitting a change. For a change to the Slint interface, start the executable, switch between Play, Installations, and Settings, resize the window, and close it. Record the platform, compiler, and checks you ran in the pull request.

For changes to launcher behavior, run the relevant checks below in a disposable game directory with an isolated user profile. Record any skipped checks and their reasons.

- **Configuration**. Start with no configuration and check the defaults. Save custom and empty arguments, restart and verify both. Check migration from `launch.conf` and confirm malformed JSON remains untouched.
- **Java**. Rescan installed runtimes. Switch between game versions with different Java requirements, check automatic selection and confirm that a mismatched manual override blocks launch.
- **Downloads**. Check offline reuse of verified files. Remove or damage a test dependency and verify that preparation restores it. Simulate a checksum failure and confirm the previous file survives. Check the progress bar and hover text.
- **Launch**. Use a trusted modern vanilla installation. Confirm the demo reaches the main menu, repeated clicks start only one process and exiting restores the Play button. Check error reporting for a nonzero exit. Record separately whether a test client or Minecraft itself ran.

## Pull requests

- Keep changes focused and explain the problem they solve.
- Update the README or architecture notes when setup, behavior, dependencies, or supported platforms change. Include the UI manifest, referenced components, and assets with changes that depend on them.
- Git pins SDL3 and Slint as upstream submodules. Propose revision updates separately and explain the reason and license impact.
- Identify the source and distribution terms of new third-party code, fonts, and artwork, and preserve their notices.
- Do not commit build output, credentials, or personal information.
- Use an imperative Conventional Commit subject, for example `docs: clarify build requirements`.

By submitting your own work, you agree to contribute it under the project's [Apache License 2.0](LICENSE).
