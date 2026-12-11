"""Exercise the actual Tk demo in a hidden window, without desktop automation."""
import sys
import os
from pathlib import Path
import tkinter as tk

ROOT = Path(__file__).resolve().parents[1]
os.environ["VIETKB_PERSONAL_FILE"] = str(ROOT / ".cache" / "demo-personal-smoke" / "personal.tsv")
sys.path.insert(0, str(ROOT))
from viet_keyboard import demo
from viet_keyboard.personal import PersonalStore

TkClass = tk.Tk


def hidden_root():
    root = TkClass()
    root.withdraw()
    return root


def descendants(widget):
    for child in widget.winfo_children():
        yield child
        yield from descendants(child)


def smoke_loop(root):
    root.update_idletasks()
    widgets = list(descendants(root))
    boxes = [widget for widget in widgets if isinstance(widget, tk.Text)]
    assert len(boxes) == 2
    assert boxes[1].get("1.0", "end-1c") == "tôi không biết các chữ "
    frame = root.winfo_children()[0]
    assert frame.winfo_reqheight() <= 750, frame.winfo_reqheight()
    # Exercise the typo field's real trace callback.
    entry = next(widget for widget in widgets if widget.winfo_class() == "TEntry")
    entry.delete(0, "end")
    entry.insert(0, "đươc")
    assert any("đươc → được" in str(widget.cget("text")) for widget in widgets
               if widget.winfo_class() == "TLabel")
    entry.delete(0, "end")
    entry.insert(0, "tôi khoogn biết các chữ...")
    assert any("tôi khoogn biết các chữ... → tôi không biết các chữ..." in str(widget.cget("text"))
               for widget in widgets if widget.winfo_class() == "TLabel")
    # Exercise personal manager callbacks against the isolated fixture file.
    next(widget for widget in widgets if widget.winfo_class() == "TButton"
         and widget.cget("text") == "Từ điển cá nhân...").invoke()
    root.update_idletasks()
    manager = next(widget for widget in root.winfo_children() if isinstance(widget, tk.Toplevel))
    manager_widgets = list(descendants(manager))
    fields = [widget for widget in manager_widgets if widget.winfo_class() == "TEntry"
              and str(widget.cget("state")) != "readonly"]
    assert len(fields) == 2
    path_field = next(widget for widget in manager_widgets if widget.winfo_class() == "TEntry"
                      and str(widget.cget("state")) == "readonly")
    assert path_field.get() == str(PersonalStore().path)
    tables = [widget for widget in manager_widgets if widget.winfo_class() == "Treeview"]
    assert len(tables) == 2
    assert tables[0]["columns"] == ("source", "suggestion", "context")
    assert tables[1]["columns"] == ("source", "suggestion")
    fields[0].insert(0, "smokebizt"); fields[1].insert(0, "biết")
    next(widget for widget in manager_widgets if widget.winfo_class() == "TButton"
         and widget.cget("text") == "Cho phép học cặp này").invoke()
    store = PersonalStore()
    assert store.load().replacements["smokebizt"] == "biết"
    next(widget for widget in manager_widgets if widget.winfo_class() == "TButton"
         and widget.cget("text") == "Không tự sửa từ này").invoke()
    assert "smokebizt" in store.load().protected
    assert "smokebizt" not in store.load().replacements
    root.update_idletasks()
    assert manager.winfo_children()[0].winfo_reqheight() <= 750
    manager.destroy()
    store.update("forget", "smokebizt")
    print(f"Tk demo smoke passed; requested content height: {frame.winfo_reqheight()} px")
    root.tk.call(root.protocol("WM_DELETE_WINDOW"))


tk.Tk = hidden_root
TkClass.mainloop = smoke_loop
demo.main()
