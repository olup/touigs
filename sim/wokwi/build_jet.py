from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
build = project / "build"
jet_source = build / "jet" / "src"
env.Append(CPPPATH=[str(build), str(jet_source), str(project / "sim" / "jet"),
                   str(project / "src")])
env.BuildSources("$BUILD_DIR/jet", str(jet_source))
