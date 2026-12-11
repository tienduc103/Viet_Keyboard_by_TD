"""Local Tk playground; handles text only inside this application."""
from __future__ import annotations
import tkinter as tk
from tkinter import ttk
from .correction import Corrector
from .session import TypingSession
from .personal import PersonalStore


def main():
    window = tk.Tk()
    window.title("Viet Keyboard by TD · MVP local")
    window.geometry("850x750")
    window.minsize(850, 750)
    frame = ttk.Frame(window, padding=24)
    frame.pack(fill="both", expand=True)
    ttk.Label(frame, text="Viet Keyboard by TD", font=("Segoe UI", 22, "bold")).pack(anchor="w")
    ttk.Label(frame, text="Thử gõ trong cửa sổ này · dữ liệu ở trên máy · không AI").pack(anchor="w", pady=(4, 12))
    controls = ttk.Frame(frame)
    controls.pack(fill="x")
    method = tk.StringVar(value="telex")
    picker = ttk.Combobox(controls, values=("telex", "vni", "english"), textvariable=method, state="readonly", width=12)
    picker.pack(side="left")
    enabled = tk.BooleanVar(value=True)
    corrector = Corrector(personal_store=PersonalStore())
    state = {"session": None, "after": None}
    ttk.Label(frame, text="Phím nhập — ví dụ: tooi khoogn bieets cacs chuwx").pack(anchor="w", pady=(16, 4))
    raw = tk.Text(frame, height=5, font=("Consolas", 13), wrap="word", undo=True)
    raw.pack(fill="x")
    raw.insert("1.0", "tooi khoogn bieets cacs chuwx ")
    ttk.Label(frame, text="Kết quả").pack(anchor="w", pady=(12, 4))
    output = tk.Text(frame, height=5, font=("Segoe UI", 15), wrap="word", state="disabled")
    output.pack(fill="x")
    status = tk.StringVar()
    ttk.Label(frame, textvariable=status, wraplength=780).pack(anchor="w", pady=(8, 8))

    def show():
        session = state["session"]
        output.configure(state="normal")
        output.delete("1.0", "end")
        output.insert("1.0", session.text)
        output.configure(state="disabled")
        changes = [f"{c.decision.original} → {c.decision.replacement}" for c in session.commits if c.decision.changed]
        suggestions = [", ".join(c.decision.suggestions) for c in session.commits if c.decision.reason == "suggest-only"]
        status.set("Đã sửa: " + "; ".join(changes) if changes else ("Gợi ý: " + "; ".join(suggestions) if suggestions else "Tự sửa khi có khoảng trắng. Từ lạ được giữ nguyên."))
        if corrector.personal_error:
            status.set("Chưa lưu/nạp được từ cá nhân: " + corrector.personal_error)

    def update():
        state["after"] = None
        text = raw.get("1.0", "end-1c")
        if len(text) > 3000:
            status.set("Ô thử nghiệm giới hạn 3.000 ký tự; hãy rút ngắn nội dung.")
            return
        try:
            if state["session"]:
                state["session"].close()
            state["session"] = TypingSession(method.get(), corrector, enabled.get())
            state["session"].type_text(text, final=False)
            show()
        except (OSError, RuntimeError, ValueError) as exc:
            status.set(str(exc))

    def schedule(_=None):
        if state["after"]:
            window.after_cancel(state["after"])
        state["after"] = window.after(25, update)

    def undo():
        if state["session"] and state["session"].undo_correction():
            show()

    ttk.Checkbutton(controls, text="Tự sửa lỗi đã xác nhận", variable=enabled, command=schedule).pack(side="left", padx=16)
    ttk.Button(controls, text="Hoàn tác lần sửa cuối", command=undo).pack(side="right")
    personal_controls = ttk.Frame(frame)
    personal_controls.pack(fill="x", pady=(8, 0))
    learning = tk.BooleanVar(value=corrector.personal.learning)

    def set_learning():
        try:
            corrector.update_personal("learning", learning=learning.get())
            status.set("Đã lưu công tắc học và hàng chờ xem xét.")
        except (OSError, ValueError) as exc:
            learning.set(corrector.personal.learning)
            status.set("Chưa lưu được: " + str(exc))

    def manage_personal():
        manager = tk.Toplevel(window)
        manager.title("Viet Keyboard by TD · Từ điển cá nhân")
        manager.geometry("760x740")
        body = ttk.Frame(manager, padding=16); body.pack(fill="both", expand=True)
        listing = tk.Listbox(body, height=4, font=("Segoe UI", 12)); listing.pack(fill="x")
        rows = []
        ttk.Label(body, text="Bảng từ nghi ngờ — chọn một hàng để điền sẵn").pack(anchor="w", pady=(10, 3))
        reviews = ttk.Treeview(body, columns=("source", "suggestion", "context"), show="headings", height=4)
        for column, title, width in (("source", "Từ gõ", 160), ("suggestion", "Gợi ý", 160), ("context", "Ngữ cảnh trái", 330)):
            reviews.heading(column, text=title); reviews.column(column, width=width, anchor="w")
        reviews.pack(fill="x")
        ttk.Label(body, text="Đã loại khỏi hàng chờ — sẽ không gợi ý lại đúng cặp này").pack(anchor="w", pady=(8, 3))
        dismissed = ttk.Treeview(body, columns=("source", "suggestion"), show="headings", height=3)
        dismissed.heading("source", text="Từ gõ"); dismissed.column("source", width=220, anchor="w")
        dismissed.heading("suggestion", text="Gợi ý đã loại"); dismissed.column("suggestion", width=430, anchor="w")
        dismissed.pack(fill="x")
        message = tk.StringVar()

        def refresh():
            listing.delete(0, "end"); rows.clear()
            for word in sorted(corrector.personal.protected):
                listing.insert("end", "Không tự sửa: " + word); rows.append(word)
            for source, target in sorted(corrector.personal.replacements.items()):
                listing.insert("end", source + " → " + target); rows.append(source)
            for item in reviews.get_children():
                reviews.delete(item)
            for word, review in sorted(corrector.personal.reviews.items()):
                reviews.insert("", "end", iid=word, values=(word, review.suggestion, review.context or "(đầu câu)"))
            for item in dismissed.get_children():
                dismissed.delete(item)
            for index, (word, suggestion) in enumerate(sorted(corrector.personal.dismissed_reviews)):
                dismissed.insert("", "end", iid=f"dismissed-{index}", values=(word, suggestion))

        ttk.Label(body, text="Từ sai / từ muốn giữ nguyên (Unicode)").pack(anchor="w", pady=(8, 0))
        source = ttk.Entry(body, font=("Segoe UI", 12)); source.pack(fill="x")
        ttk.Label(body, text="Từ đúng (Unicode)").pack(anchor="w", pady=(8, 0))
        target = ttk.Entry(body, font=("Segoe UI", 12)); target.pack(fill="x")
        buttons = ttk.Frame(body); buttons.pack(fill="x", pady=12)

        def change(kind):
            word = source.get()
            chosen_target = target.get()
            if kind == "forget":
                selected = listing.curselection()
                if not selected:
                    return
                word = rows[selected[0]]
            elif kind == "dismiss-review":
                selected = reviews.selection()
                if not selected:
                    return
                word = selected[0]
            elif kind == "restore-review":
                selected = dismissed.selection()
                if not selected:
                    return
                word, chosen_target = dismissed.item(selected[0])["values"]
            try:
                corrector.update_personal(kind, word, chosen_target)
                refresh(); message.set("Đã lưu local."); schedule()
            except (OSError, ValueError) as exc:
                message.set("Chưa lưu được: " + str(exc))

        def select_review(_event=None):
            selected = reviews.selection()
            if not selected:
                return
            word = selected[0]; review = corrector.personal.reviews[word]
            source.delete(0, "end"); source.insert(0, word)
            target.delete(0, "end"); target.insert(0, review.suggestion)

        reviews.bind("<<TreeviewSelect>>", select_review)
        ttk.Button(buttons, text="Cho phép học cặp này", command=lambda: change("replace")).pack(side="left")
        ttk.Button(buttons, text="Không tự sửa từ này", command=lambda: change("protect")).pack(side="left", padx=8)
        ttk.Button(buttons, text="Xóa mục chọn", command=lambda: change("forget")).pack(side="left")
        ttk.Button(body, text="Bỏ khỏi bảng nghi ngờ", command=lambda: change("dismiss-review")).pack(anchor="e")
        ttk.Button(body, text="Cho phép gợi ý lại cặp đã chọn", command=lambda: change("restore-review")).pack(anchor="e", pady=(4, 0))
        ttk.Label(body, textvariable=message, wraplength=620).pack(anchor="w")
        ttk.Label(body, text="File local (có thể chọn/copy đường dẫn):").pack(anchor="w", pady=(8, 0))
        path = ttk.Entry(body)
        path.insert(0, str(corrector.personal_store.path)); path.configure(state="readonly")
        path.pack(fill="x")
        refresh()

    ttk.Checkbutton(personal_controls, text="Học và lưu hàng chờ xem xét (local)", variable=learning, command=set_learning).pack(side="left")
    ttk.Button(personal_controls, text="Từ điển cá nhân...", command=manage_personal).pack(side="right")
    picker.bind("<<ComboboxSelected>>", schedule)
    raw.bind("<KeyRelease>", schedule)
    ttk.Label(frame, text="Thử sửa từ hoặc câu Unicode — ví dụ: tôi khoogn biết các chữ...").pack(anchor="w", pady=(8, 4))
    sample = tk.StringVar(value="ngừoi")
    sample_entry = ttk.Entry(frame, textvariable=sample, font=("Segoe UI", 13))
    sample_entry.pack(fill="x")
    result = tk.StringVar()
    ttk.Label(frame, textvariable=result).pack(anchor="w", pady=6)

    def correct_sample(*_):
        text = sample.get()
        if any(c.isspace() for c in text):
            result.set(text + " → " + corrector.correct_text(text, enabled=enabled.get()))
            return
        decision = corrector.correct(text, enabled=enabled.get())
        result.set(f"{decision.original} → {decision.replacement}" +
                   (" · Gợi ý: " + ", ".join(decision.suggestions) if decision.suggestions and not decision.changed else ""))

    sample.trace_add("write", correct_sample)
    enabled.trace_add("write", correct_sample)
    ttk.Label(frame, text="Ô phím nhập cần bàn phím Latin; tắt bộ gõ Windows bên ngoài khi thử.\nChế độ English giữ nguyên phím nhập. Demo này chỉ xử lý nội dung trong cửa sổ này.", wraplength=780).pack(anchor="w", pady=(8, 0))

    def close():
        if state["session"]:
            state["session"].close()
        window.destroy()

    window.protocol("WM_DELETE_WINDOW", close)
    correct_sample()
    update()
    raw.focus_set()
    window.mainloop()
