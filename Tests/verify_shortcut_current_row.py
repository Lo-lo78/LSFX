from pathlib import Path

panel = (Path(__file__).resolve().parents[1] / "Source/ShortcutEditorPanel.h").read_text()
assert 'list.selectRow (0);\n        updateCurrentRowAccessibility();' in panel
assert 'void updateCurrentRowAccessibility()' in panel
helper = panel.split('void updateCurrentRowAccessibility()', 1)[1].split('void selectedRowsChanged', 1)[0]
assert 'list.getSelectedRow()' in helper
assert 'getNameForRow (row)' in helper
assert 'list.setTitle (title);' in helper
for method in ('void selectedRowsChanged (int row) override', 'void announceSelectedRow()'):
    assert 'updateCurrentRowAccessibility();' in panel.split(method, 1)[1].split('}', 1)[0]
assert 'void refresh() { list.updateContent(); updateCurrentRowAccessibility(); list.repaint(); }' in panel
assert 'list.selectRow (row);' in panel.split('if (lookup)', 1)[1]
print('PASS: shortcut list current-row accessibility wiring')
