# Bloodshot

Bloodshot is a local screenshot app. Use the [screenshot skill](.agents/skills/bloodshot-screenshot/SKILL.md) for user-requested captures.

## Work on the code

Use Blood 0.0.28 with its matching `std-store`. See [Build](README.md#build) for native dependencies.
Run `blood pkg fetch` once from the repository root. The checks use the locked package offline.

| Task | Command |
| --- | --- |
| Check types, lint and run pure tests without native tools | `./check.sh --vm` |
| Run a focused test | `blood --frozen test --engine vm -k drawing` |
| Check, lint, build and run all native tests | `./check.sh` |
| Also compare CLI and mouse capture on a private Linux display | `./check.sh --x11` |
| Find private functions and their callers | `blood --frozen map --outline src/session.blood` and `blood --frozen show --callers bloodshot.record` |

Use the [verification guide](docs/verification.md) for Windows, X11 tools and cache setup.
Report which checks ran. A VM test cannot verify the executable or native desktop APIs.
Use private displays for tests. Running Bloodshot without arguments captures the desktop.

## Find the change

- Edit `src/cli.blood` for argument parsing, region bounds and JSON. Check `src/main.blood` for help, dispatch, settings and keys.
- Edit `src/session.blood` for selection, stack order and input. Match control positions in `src/render.blood`.
- Keep source pixels intact. Store strokes in source coordinates. Use `flatten` for export and `src/canvas.blood` for PNG output.
- Check all [desktop backends](docs/architecture.md) when changing shared options or actions. Keep native symbols in `package.blood`.
- Add regression tests to `src/tests.blood`. Use `@tag("native")` for host effects, including `std.sys.MemFs`.
- Keep file capture separate from previews. Reject invalid regions. Never overwrite a file or remove a portal file.
- Update the CLI help, README and screenshot skill together when the command changes.

Use `blood guide testing` and `blood guide ffi` for local language help.
Keep generated files in `build/`. Leave `.tools/`, `dist/` and local captures out of Git.
