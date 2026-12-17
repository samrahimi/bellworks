"""Temporary extraction while the Mac headers must remain entirely untouched."""
from pathlib import Path
import re, sys

src, out = Path('.tools/shared'), Path('.tools')
ui = (src/'workshop/WorkshopUI.h').read_text()
# This single contiguous section is already plain C++, inside an AppKit class.
draw = ui[ui.index('    static constexpr unsigned colors'):ui.index('    static void lineText')]
assert 'void draw() override' in draw and 'Model::machine' in draw
(out/'scene.inc').write_text(draw)

# Use the actual enum for the HTML adapter, even when new actions are inserted.
editor = (src/'workshop/Editor.h').read_text()
tools = editor.split('enum class Tool {')[1].split('};')[0]
values = [s.strip() for s in tools.split(',') if s.strip()]
assert all(re.fullmatch('[a-zA-Z]+', v) for v in values)
(out/'tools.inc').write_text(''.join(f'case Tool::{v}: return "{v}";\n' for v in values))

# The browser dispatches canvas events separately from DOM controls.
# Let the host bypass fixed Mac hit boxes for events on the 3D scene.
hit_test = 'Target at(float x, float y) const {'
assert editor.count(hit_test) == 1
(out/'BrowserEditor.h').write_text(editor.replace(hit_test, 'virtual ' + hit_test))

# Feed StageKit's OBJ reader a memory stream in place of std::ifstream.
obj = (Path(sys.argv[1])/'StageKit/modules/mesh/OBJ.cpp').read_text()
obj = obj.replace('#include "Mesh.h"', '#include <StageKit/modules/mesh/Mesh.h>')
obj = obj.replace('Data loadOBJ(const string &path) {\n    std::ifstream file(path);',
                  'Data parseOBJ(const string &text, const string &path) {\n    std::istringstream file(text);')
obj = obj.replace('data.indices.push_back(id);', '''if (data.indices.size() >= 300000) throw error("Too many triangles");
                    data.indices.push_back(id);''')
assert 'Data parseOBJ(' in obj and 'Too many triangles' in obj
(out/'obj.inc').write_text(obj)

# Keep the native guide estimator, socket parser and snapping in sync.
# Only the Mac file check and disk read change for a browser-supplied OBJ.
wizard = (src/'workshop/Wizard.mm').read_text()
wizard = wizard[wizard.index('static V guess('):wizard.index('void install(')]
assert 'vector<V> sockets(' in wizard and 'static V snap(' in wizard
disk = '    checkFile(obj);\n    Model m;\n    m.mesh = Meshes::loadOBJ(obj);'
assert wizard.count(disk) == 1 and '@' not in wizard
wizard = wizard.replace(disk, '    Model m;\n    m.mesh = Meshes::parseOBJ(obj, "model.obj");')
(out/'wizard.inc').write_text(wizard)

# The Mac implementation mixes ImageIO with the C++ decal model and drawing.
# Keep the type, original-image accessor and placement on the shared path.
decal = (src/'workshop/Decal.mm').read_text()
pieces = []
for signature, end in [('struct Decal {', '};'), ('string encodeDecal(', '}'), ('void drawDecal(', '}')]:
    start = decal.index(signature)
    stop = decal.index('\n' + end, start) + 1 + len(end)
    pieces.append(decal[start:stop])
assert '@' not in ''.join(pieces) and 'surface.draw(' in pieces[-1]
(out/'decal.inc').write_text('\n\n'.join(pieces) + '\n')
