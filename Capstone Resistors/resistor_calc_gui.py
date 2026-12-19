import csv
import threading
import tkinter as tk
from collections import Counter
from tkinter import filedialog, ttk


def parse_ohms(value_str: str) -> float:
    """Convert strings like '4.7k', '1M', or '220' into Ohms."""
    s = value_str.strip().lower().replace("ω", "").replace("ohm", "")
    multipliers = {"k": 1e3, "m": 1e6, "g": 1e9}
    if not s:
        raise ValueError("Empty resistance value.")
    if s[-1] in multipliers:
        return float(s[:-1]) * multipliers[s[-1]]
    return float(s)


def format_ohms(ohms: float) -> str:
    """Format Ohms into a readable string (e.g., 4.7kΩ)."""
    if ohms >= 1e6:
        return f"{ohms / 1e6:.3g}MΩ"
    if ohms >= 1e3:
        return f"{ohms / 1e3:.3g}kΩ"
    return f"{ohms:.3g}Ω"


def combine_expr(op: str, expr1: tuple, expr2: tuple) -> tuple:
    """Build a flattened expression tree for series ('+') or parallel ('||')."""
    parts = []
    for e in (expr1, expr2):
        if e[0] == op:
            parts.extend(e[1])
        else:
            parts.append(e)
    return (op, tuple(parts))


def format_expr(expr: tuple, parent_op: str | None = None) -> str:
    """Render an expression tree with minimal, clean parentheses."""
    op, payload = expr
    if op == "R":
        return payload

    sep = " + " if op == "+" else " || "
    rendered = sep.join(format_expr(child, op) for child in payload)

    # Only wrap in parentheses when nested inside a different operator
    if parent_op is not None and parent_op != op:
        return f"({rendered})"
    return rendered


def load_inventory(filename: str):
    """Load resistors from CSV as a list of (id, resistance, quantity, wattage)."""
    inventory = []
    with open(filename, newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for idx, row in enumerate(reader):
            r = parse_ohms(row["resistance"])
            qty = int(row["quantity"])
            w = float(row["wattage"])
            if qty > 0 and r > 0 and w > 0:
                inventory.append((idx, r, qty, w))
    return inventory


def can_combine(used1: Counter, used2: Counter, max_qty: dict) -> bool:
    """Ensure combining two groups doesn't exceed available inventory."""
    for idx, count in used2.items():
        if used1[idx] + count > max_qty[idx]:
            return False
    return True


def prune_candidates(candidates: list, target_r: float, max_keep: int) -> list:
    """
    Keep up to max_keep candidates:
    - Half closest to target_r (preferring higher wattage on ties).
    - Half spread across the resistance range to preserve building blocks.
    """
    if len(candidates) <= max_keep:
        return candidates

    half = max_keep // 2
    by_error = sorted(
        candidates,
        key=lambda c: (abs(c[0] - target_r) / target_r, -c[1]),
    )
    kept = by_error[:half]
    kept_ids = {id(c) for c in kept}

    rest = [c for c in candidates if id(c) not in kept_ids]
    rest.sort(key=lambda c: c[0])
    slots = max_keep - len(kept)

    if rest and slots > 0:
        step = len(rest) / slots
        for i in range(slots):
            start = int(i * step)
            end = max(start + 1, int((i + 1) * step))
            best_in_slice = max(rest[start:end], key=lambda c: c[1])
            kept.append(best_in_slice)

    return kept


class ResistorApp:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.root.title("Resistor Combination Calculator")
        self.root.geometry("880x500")

        self.pause_event = threading.Event()
        self.stop_event = threading.Event()
        self.worker_thread = None

        self._build_ui()

    def _build_ui(self):
        top = ttk.Frame(self.root, padding=10)
        top.pack(fill="x")

        # Row 0: CSV file picker
        ttk.Label(top, text="CSV File:").grid(row=0, column=0, sticky="w", pady=3)
        self.csv_var = tk.StringVar(value="resistors.csv")
        ttk.Entry(top, textvariable=self.csv_var, width=48).grid(
            row=0, column=1, columnspan=3, sticky="we", padx=5
        )
        ttk.Button(top, text="Browse...", command=self._browse_csv).grid(
            row=0, column=4, sticky="w"
        )

        # Row 1: Target & Wattage
        ttk.Label(top, text="Target Resistance:").grid(row=1, column=0, sticky="w", pady=3)
        self.target_var = tk.StringVar(value="330")
        ttk.Entry(top, textvariable=self.target_var, width=15).grid(
            row=1, column=1, sticky="w", padx=5
        )

        ttk.Label(top, text="Min Wattage (W):").grid(row=1, column=2, sticky="w", pady=3)
        self.watt_var = tk.StringVar(value="0.5")
        ttk.Entry(top, textvariable=self.watt_var, width=15).grid(
            row=1, column=3, sticky="w", padx=5
        )

        # Row 2: Max Resistors & Pruning Limit
        ttk.Label(top, text="Max Resistors:").grid(row=2, column=0, sticky="w", pady=3)
        self.max_n_var = tk.StringVar(value="4")
        ttk.Entry(top, textvariable=self.max_n_var, width=15).grid(
            row=2, column=1, sticky="w", padx=5
        )

        ttk.Label(top, text="Max Candidates / Level:").grid(row=2, column=2, sticky="w", pady=3)
        self.prune_var = tk.StringVar(value="400")
        ttk.Entry(top, textvariable=self.prune_var, width=15).grid(
            row=2, column=3, sticky="w", padx=5
        )

        # Control Buttons
        btn_frame = ttk.Frame(self.root, padding=(10, 0, 10, 8))
        btn_frame.pack(fill="x")

        self.start_btn = ttk.Button(btn_frame, text="Start", command=self.start)
        self.start_btn.pack(side="left", padx=(0, 6))

        self.pause_btn = ttk.Button(
            btn_frame, text="Pause", command=self.toggle_pause, state="disabled"
        )
        self.pause_btn.pack(side="left", padx=(0, 6))

        self.stop_btn = ttk.Button(
            btn_frame, text="Stop", command=self.stop, state="disabled"
        )
        self.stop_btn.pack(side="left")

        # Results Table
        table_frame = ttk.Frame(self.root, padding=(10, 0, 10, 6))
        table_frame.pack(fill="both", expand=True)

        columns = ("count", "resistance", "error", "wattage", "combo")
        self.tree = ttk.Treeview(
            table_frame, columns=columns, show="headings", selectmode="browse"
        )

        self.tree.heading("count", text="Count")
        self.tree.heading("resistance", text="Resistance")
        self.tree.heading("error", text="Error")
        self.tree.heading("wattage", text="Max Power")
        self.tree.heading("combo", text="Combination  (+ = series, || = parallel)")

        self.tree.column("count", width=85, anchor="center", stretch=False)
        self.tree.column("resistance", width=100, anchor="e", stretch=False)
        self.tree.column("error", width=85, anchor="e", stretch=False)
        self.tree.column("wattage", width=90, anchor="e", stretch=False)
        self.tree.column("combo", width=480, anchor="w", stretch=True)

        y_scroll = ttk.Scrollbar(table_frame, orient="vertical", command=self.tree.yview)
        x_scroll = ttk.Scrollbar(table_frame, orient="horizontal", command=self.tree.xview)
        self.tree.configure(yscrollcommand=y_scroll.set, xscrollcommand=x_scroll.set)

        self.tree.grid(row=0, column=0, sticky="nsew")
        y_scroll.grid(row=0, column=1, sticky="ns")
        x_scroll.grid(row=1, column=0, sticky="ew")

        table_frame.rowconfigure(0, weight=1)
        table_frame.columnconfigure(0, weight=1)

        # Click a row to copy its combination
        self.tree.bind("<<TreeviewSelect>>", self._copy_selected_combo)

        # Status bar
        self.status_var = tk.StringVar(value="Ready.")
        ttk.Label(self.root, textvariable=self.status_var, padding=(10, 0, 10, 8)).pack(
            fill="x"
        )

    def _browse_csv(self):
        path = filedialog.askopenfilename(
            title="Select Resistor CSV",
            filetypes=[("CSV files", "*.csv"), ("All files", "*.*")],
        )
        if path:
            self.csv_var.set(path)

    def _copy_selected_combo(self, _event):
        selected = self.tree.selection()
        if not selected:
            return
        values = self.tree.item(selected[0], "values")
        if values and len(values) == 5 and values[4] and not values[4].startswith("No valid"):
            self.root.clipboard_clear()
            self.root.clipboard_append(values[4])
            self.set_status(f"Copied to clipboard: {values[4]}")

    def add_row(self, count_str: str, res_str: str, err_str: str, watt_str: str, combo_str: str):
        """Thread-safe insert into the results table."""
        def _insert():
            item_id = self.tree.insert(
                "", "end", values=(count_str, res_str, err_str, watt_str, combo_str)
            )
            self.tree.see(item_id)

        self.root.after(0, _insert)

    def set_status(self, text: str):
        """Thread-safe status bar update."""
        self.root.after(0, lambda: self.status_var.set(text))

    def start(self):
        try:
            inventory = load_inventory(self.csv_var.get().strip())
            if not inventory:
                raise ValueError("No valid resistors found in the CSV file.")
            target_r = parse_ohms(self.target_var.get())
            if target_r <= 0:
                raise ValueError("Target resistance must be greater than 0.")
            min_w = float(self.watt_var.get())
            max_n = int(self.max_n_var.get())
            max_keep = max(20, int(self.prune_var.get()))
        except Exception as e:
            self.set_status(f"Input error: {e}")
            return

        # Clear previous table rows
        for item in self.tree.get_children():
            self.tree.delete(item)

        self.stop_event.clear()
        self.pause_event.set()

        self.start_btn.configure(state="disabled")
        self.pause_btn.configure(state="normal", text="Pause")
        self.stop_btn.configure(state="normal")

        self.worker_thread = threading.Thread(
            target=self._run_search,
            args=(inventory, target_r, min_w, max_n, max_keep),
            daemon=True,
        )
        self.worker_thread.start()

    def toggle_pause(self):
        if self.pause_event.is_set():
            self.pause_event.clear()
            self.pause_btn.configure(text="Resume")
            self.set_status("Paused. Click Resume to continue or Stop to cancel.")
        else:
            self.pause_event.set()
            self.pause_btn.configure(text="Pause")
            self.set_status("Resuming...")

    def stop(self):
        self.stop_event.set()
        self.pause_event.set()
        self.set_status("Stopping...")

    def _finish_ui(self, status_msg: str):
        def _reset():
            self.start_btn.configure(state="normal")
            self.pause_btn.configure(state="disabled", text="Pause")
            self.stop_btn.configure(state="disabled")
            self.status_var.set(status_msg)

        self.root.after(0, _reset)

    def _emit_result(self, n: int, best, target_r: float, min_w: float, partial=False):
        count_label = f"{n} (partial)" if partial else str(n)
        if best is None:
            self.add_row(count_label, "—", "—", "—", f"No valid combination meets {min_w}W")
            return

        best_r, best_w, best_expr, _ = best
        err_pct = ((best_r - target_r) / target_r) * 100
        self.add_row(
            count_label,
            format_ohms(best_r),
            f"{err_pct:+.2f}%",
            f"{best_w:.2f}W",
            format_expr(best_expr),
        )

    def _run_search(self, inventory, target_r: float, min_w: float, max_n: int, max_keep: int):
        max_qty = {idx: qty for idx, _, qty, _ in inventory}

        # Level 1: single resistors (emit immediately)
        levels = {1: []}
        best_1 = None
        for idx, r, qty, w in inventory:
            expr = ("R", f"{format_ohms(r)} [{w:g}W]")
            cand = (r, w, expr, Counter({idx: 1}))
            levels[1].append(cand)
            if w >= min_w:
                if best_1 is None or abs(r - target_r) < abs(best_1[0] - target_r):
                    best_1 = cand

        self._emit_result(1, best_1, target_r, min_w)

        # Levels 2 .. max_n
        for n in range(2, max_n + 1):
            if self.stop_event.is_set():
                break

            self.set_status(f"Computing level {n} of {max_n}...")
            seen = {}
            best_n = None
            checked = 0

            for i in range(1, n // 2 + 1):
                j = n - i
                list_a = levels[i]
                list_b = levels[j]

                for a_idx, (r1, w1, exp1, u1) in enumerate(list_a):
                    start_b = a_idx if i == j else 0
                    for r2, w2, exp2, u2 in list_b[start_b:]:
                        if not self.pause_event.is_set():
                            self.pause_event.wait()
                        if self.stop_event.is_set():
                            break

                        checked += 1
                        if checked % 5000 == 0:
                            self.set_status(
                                f"Level {n}/{max_n}: checked {checked:,} pairs ({len(seen):,} unique)..."
                            )

                        if not can_combine(u1, u2, max_qty):
                            continue

                        combined_u = u1 + u2
                        u_key = tuple(sorted(combined_u.items()))

                        # Series
                        r_ser = r1 + r2
                        w_ser = min(w1 / r1, w2 / r2) * r_ser
                        key_ser = (round(r_ser, 4), round(w_ser, 4), u_key)
                        if key_ser not in seen:
                            cand_ser = (r_ser, w_ser, combine_expr("+", exp1, exp2), combined_u)
                            seen[key_ser] = cand_ser
                            if w_ser >= min_w and (
                                best_n is None or abs(r_ser - target_r) < abs(best_n[0] - target_r)
                            ):
                                best_n = cand_ser

                        # Parallel
                        r_par = (r1 * r2) / (r1 + r2)
                        w_par = min(w1 * r1, w2 * r2) / r_par
                        key_par = (round(r_par, 4), round(w_par, 4), u_key)
                        if key_par not in seen:
                            cand_par = (r_par, w_par, combine_expr("||", exp1, exp2), combined_u)
                            seen[key_par] = cand_par
                            if w_par >= min_w and (
                                best_n is None or abs(r_par - target_r) < abs(best_n[0] - target_r)
                            ):
                                best_n = cand_par

                    if self.stop_event.is_set():
                        break
                if self.stop_event.is_set():
                    break

            stopped_early = self.stop_event.is_set()
            self._emit_result(n, best_n, target_r, min_w, partial=stopped_early)

            if stopped_early:
                break

            # Prune before moving to level n + 1
            raw_list = list(seen.values())
            if n < max_n:
                pruned = prune_candidates(raw_list, target_r, max_keep)
                levels[n] = pruned

        if self.stop_event.is_set():
            self._finish_ui("Stopped by user.")
        else:
            self._finish_ui("Done. Click any row to copy its combination.")


if __name__ == "__main__":
    root = tk.Tk()
    app = ResistorApp(root)
    root.mainloop()