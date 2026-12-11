from datetime import date
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
build = project / "build"
jet_source = build / "jet" / "src"
env.Append(CPPPATH=[str(build), str(jet_source), str(project / "sim" / "jet"),
                   str(project / "src")])
env.BuildSources("$BUILD_DIR/jet", str(jet_source))

if env.subst('$PIOENV').startswith('cactus'):
    env.Append(CPPDEFINES=[("TOUIG_BUILD_DAY", (date.today() - date(1970, 1, 1)).days)])
    env.BuildSources('$BUILD_DIR/cactus_renderer', str(project / 'sim' / 'jet'),
                     src_filter=['+<cactus.cpp>'])
