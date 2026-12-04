#!/usr/bin/env python3
"""Panneau d'administration graphique du serveur R-Type.

Lance ./r-type_server comme sous-processus et branche ses flux :
  - stdout / stderr  -> journal en couleur, filtrable par catégorie ([server], [room N],
                        [chat], [admin], [accounts], [cheat], [rate], erreurs)
  - stdin            <- les commandes de la console admin (AdminConsole.cpp) :
                        help, stats [user], rooms, players, scores, kick, ban, unban, say, quit

Les réponses de 'players', 'rooms', 'scores' et 'stats' sont aussi lues pour remplir
les tableaux de droite, rafraîchis tout seuls (sans polluer le journal) si on le souhaite.
L'onglet Comptes lit la base auth/db/accounts.json (lecture seule).

Usage (depuis la racine du dépôt ; ./r-type_server sans --cli ouvre aussi ce panneau) :
    python3 games/rtype/utils/server_gui.py [--server ./r-type_server] [--port 4242] [--autostart]

Tkinter seulement (bibliothèque standard ; sous Debian/Ubuntu : sudo apt install python3-tk).
"""

import argparse
import json
import os
import queue
import re
import subprocess
import sys
import threading
import time
import tkinter as tk
from datetime import datetime
from pathlib import Path
from tkinter import filedialog, messagebox, ttk

GAME_DIR = Path(__file__).resolve().parent.parent          # games/rtype
REPO_ROOT = GAME_DIR.parent.parent                          # where the binaries are
DEFAULT_SERVER = REPO_ROOT / ("r-type_server.exe" if os.name == "nt" else "r-type_server")
DEFAULT_ACCOUNTS = GAME_DIR / "server/src/auth/db/accounts.json"
DEFAULT_PORT = 4242

# Commandes de AdminConsole::execute : (nom, argument, description)
COMMANDS = [
    ("help", "", "affiche la liste des commandes"),
    ("stats", "[username]", "statistiques réseau (globales ou d'un joueur)"),
    ("rooms", "", "liste les rooms ouvertes"),
    ("players", "", "liste les joueurs : room, siège, IP:port"),
    ("scores", "", "les 10 meilleurs scores"),
    ("kick", "<username>", "retire un joueur de sa room"),
    ("ban", "<username>", "retire un joueur et refuse son compte"),
    ("unban", "<username>", "accepte de nouveau un compte banni"),
    ("say", "<message>", "envoie un message à tous les joueurs"),
    ("quit", "", "arrête le serveur"),
]
COMMAND_NAMES = [name for name, _, _ in COMMANDS]

# Catégories du journal : (tag, libellé, couleur)
CATEGORIES = [
    ("server", "[server]", "#5fd7ff"),
    ("room", "[room]", "#c792ea"),
    ("chat", "[chat]", "#87d787"),
    ("admin", "[admin]", "#ffd75f"),
    ("accounts", "[accounts]", "#82aaff"),
    ("cheat", "[cheat]", "#ff9e64"),
    ("rate", "[rate]", "#ff9e64"),
    ("error", "erreurs (stderr)", "#ff5f5f"),
    ("cmd", "commandes envoyées", "#a8a8a8"),
    ("gui", "messages GUI", "#6c6c6c"),
    ("other", "autres", "#d0d0d0"),
]
CATEGORY_COLORS = {tag: color for tag, _, color in CATEGORIES}

TAG_RE = re.compile(r"^\[(server|room \d+|chat|admin|accounts|cheat|rate)\]")

# Formats des réponses de NetServer.cpp
PLAYER_RE = re.compile(r"^\[admin\] room (\d+) seat (\d+) : (\S+) \(([^)]*)\)$")
ROOM_RE = re.compile(r"^\[admin\] room (\d+) : (\d+)/(\d+) players, level (\d+)$")
SCORE_RE = re.compile(r"^\[admin\] (\d+)\. (\S+) : (\d+)$")
STATS_RE = re.compile(r"^\[server\] Stats: (\d+) packets sent, (\d+) bytes sent, "
                      r"(\d+) packets received, (\d+) bytes received\.$")
AVERAGE_RE = re.compile(r"^\[server\] Average packet size: (\d+) bytes sent, (\d+) bytes received\.$")
ROOM_EVENT_RE = re.compile(r"^\[room \d+\] (opened|closed|game won)")
LISTENING_RE = re.compile(r"^\[server\] listening on port (\d+)")
# Réponses des rafraîchissements automatiques, cachées du journal
SILENT_RE = [PLAYER_RE, ROOM_RE, STATS_RE, AVERAGE_RE,
             re.compile(r"^\[admin\] no (open room|connected player)$")]

SILENT_WINDOW = 1.0      # secondes pendant lesquelles une réponse est attribuée au rafraîchissement
REFRESH_MS = 3000
POLL_MS = 40
MAX_LOG_LINES = 20000

BG = "#1c1c1c"
BG_ALT = "#262626"
FG = "#e4e4e4"
ACCENT = "#5fafff"


def human_bytes(value):
    value = float(value)
    for unit in ("o", "Kio", "Mio", "Gio"):
        if value < 1024 or unit == "Gio":
            return f"{value:.0f} {unit}" if unit == "o" else f"{value:.1f} {unit}"
        value /= 1024
    return str(value)


class ServerProcess:
    """Le serveur en sous-processus : deux threads lisent stdout/stderr dans une file."""

    def __init__(self, events):
        self._events = events
        self._proc = None

    @property
    def running(self):
        return self._proc is not None and self._proc.poll() is None

    @property
    def pid(self):
        return self._proc.pid if self._proc else None

    def start(self, binary, port, cwd):
        env = dict(os.environ, PYTHONUNBUFFERED="1")
        kwargs = {}
        if os.name == "nt":
            kwargs["creationflags"] = subprocess.CREATE_NO_WINDOW
        self._proc = subprocess.Popen(
            [str(binary), "--cli", "-p", str(port)], cwd=str(cwd), env=env,
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            text=True, encoding="utf-8", errors="replace", bufsize=1, **kwargs)
        proc = self._proc
        threading.Thread(target=self._read, args=(proc.stdout, "out"), daemon=True).start()
        threading.Thread(target=self._read, args=(proc.stderr, "err"), daemon=True).start()
        threading.Thread(target=self._wait, args=(proc,), daemon=True).start()

    def _read(self, stream, kind):
        for line in iter(stream.readline, ""):
            self._events.put((kind, line.rstrip("\r\n")))
        stream.close()

    def _wait(self, proc):
        code = proc.wait()
        self._events.put(("exit", code))

    def send(self, line):
        if not self.running:
            return False
        try:
            self._proc.stdin.write(line + "\n")
            self._proc.stdin.flush()
            return True
        except (BrokenPipeError, OSError):
            return False

    def stop(self, timeout=3.0):
        """'quit' d'abord (arrêt propre des rooms), puis terminate, puis kill."""
        if not self.running:
            return
        proc = self._proc
        self.send("quit")

        def escalate():
            try:
                proc.wait(timeout)
            except subprocess.TimeoutExpired:
                proc.terminate()
                try:
                    proc.wait(timeout)
                except subprocess.TimeoutExpired:
                    proc.kill()
        threading.Thread(target=escalate, daemon=True).start()

    def kill(self):
        if self.running:
            self._proc.kill()


class ServerGui(tk.Tk):
    def __init__(self, args):
        super().__init__()
        self.title("R-Type — Panneau serveur")
        self.geometry("1360x820")
        self.minsize(1000, 600)
        self.configure(bg=BG)

        self._events = queue.Queue()
        self._server = ServerProcess(self._events)
        self._history = []
        self._history_pos = 0
        self._silent_until = 0.0
        self._last_category = "other"
        self._started_at = None
        self._line_count = 0
        self._players_pending = False
        self._rooms_pending = False
        self._scores_pending = False
        self._log_entries = []          # (horodatage, catégorie, texte) pour réappliquer les filtres

        self.var_binary = tk.StringVar(value=str(args.server))
        self.var_port = tk.StringVar(value=str(args.port))
        self.var_accounts = tk.StringVar(value=str(args.accounts))
        self.var_autoscroll = tk.BooleanVar(value=True)
        self.var_timestamps = tk.BooleanVar(value=True)
        self.var_autorefresh = tk.BooleanVar(value=True)
        self.var_search = tk.StringVar()
        self.var_user = tk.StringVar()
        self.var_say = tk.StringVar()
        self.var_command = tk.StringVar()
        self.var_status = tk.StringVar(value="Arrêté")
        self.filters = {tag: tk.BooleanVar(value=True) for tag, _, _ in CATEGORIES}
        self.stats_vars = {key: tk.StringVar(value="—") for key in
                           ("psent", "bsent", "precv", "brecv", "avgsent", "avgrecv", "uptime", "lines")}

        self._setup_style()
        self._build_ui()
        self._load_accounts()
        self._update_buttons()
        self.protocol("WM_DELETE_WINDOW", self._on_close)
        self.after(POLL_MS, self._poll)
        self.after(REFRESH_MS, self._auto_refresh)
        self.after(1000, self._tick)
        if args.autostart:
            self.after(200, self.start_server)

    # ------------------------------------------------------------------ style / UI

    def _setup_style(self):
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure(".", background=BG, foreground=FG, fieldbackground=BG_ALT,
                        bordercolor="#3a3a3a", lightcolor=BG, darkcolor=BG, font=("TkDefaultFont", 10))
        style.configure("TLabelframe", background=BG)
        style.configure("TLabelframe.Label", background=BG, foreground=ACCENT, font=("TkDefaultFont", 10, "bold"))
        style.configure("TButton", background="#303030", foreground=FG, padding=(8, 4))
        style.map("TButton", background=[("active", "#3d3d3d"), ("disabled", "#242424")],
                  foreground=[("disabled", "#666666")])
        style.configure("Danger.TButton", background="#5a1f1f")
        style.map("Danger.TButton", background=[("active", "#7a2a2a"), ("disabled", "#242424")])
        style.configure("Go.TButton", background="#1f4a2a")
        style.map("Go.TButton", background=[("active", "#2a6a3a"), ("disabled", "#242424")])
        style.configure("TEntry", foreground=FG, insertcolor=FG)
        style.configure("TCombobox", foreground=FG, arrowcolor=FG)
        style.map("TCombobox", fieldbackground=[("readonly", BG_ALT)])
        style.configure("TCheckbutton", background=BG, foreground=FG)
        style.map("TCheckbutton", background=[("active", BG)])
        style.configure("TNotebook", background=BG, borderwidth=0)
        style.configure("TNotebook.Tab", background="#2a2a2a", foreground=FG, padding=(10, 4))
        style.map("TNotebook.Tab", background=[("selected", "#3a3a3a")])
        style.configure("Treeview", background=BG_ALT, fieldbackground=BG_ALT, foreground=FG, rowheight=22)
        style.configure("Treeview.Heading", background="#303030", foreground=FG)
        style.map("Treeview", background=[("selected", "#2f5f8f")])
        style.configure("Status.TLabel", font=("TkDefaultFont", 11, "bold"))
        style.configure("Stat.TLabel", foreground=ACCENT, font=("TkFixedFont", 10))
        self.option_add("*TCombobox*Listbox.background", BG_ALT)
        self.option_add("*TCombobox*Listbox.foreground", FG)

    def _build_ui(self):
        self._build_toolbar()
        paned = ttk.PanedWindow(self, orient=tk.HORIZONTAL)
        paned.pack(fill=tk.BOTH, expand=True, padx=8, pady=(0, 8))
        left = ttk.Frame(paned)
        right = ttk.Frame(paned, width=470)
        paned.add(left, weight=3)
        paned.add(right, weight=2)
        self._build_log(left)
        self._build_side(right)

    def _build_toolbar(self):
        bar = ttk.Frame(self, padding=8)
        bar.pack(fill=tk.X)
        ttk.Label(bar, text="Binaire").pack(side=tk.LEFT)
        ttk.Entry(bar, textvariable=self.var_binary, width=46).pack(side=tk.LEFT, padx=4)
        ttk.Button(bar, text="…", width=3, command=self._browse_binary).pack(side=tk.LEFT)
        ttk.Label(bar, text="Port").pack(side=tk.LEFT, padx=(12, 0))
        ttk.Entry(bar, textvariable=self.var_port, width=7).pack(side=tk.LEFT, padx=4)
        self.btn_start = ttk.Button(bar, text="▶ Démarrer", style="Go.TButton", command=self.start_server)
        self.btn_start.pack(side=tk.LEFT, padx=(12, 4))
        self.btn_stop = ttk.Button(bar, text="■ Arrêter (quit)", style="Danger.TButton", command=self.stop_server)
        self.btn_stop.pack(side=tk.LEFT, padx=4)
        self.btn_kill = ttk.Button(bar, text="✖ Tuer", style="Danger.TButton", command=self.kill_server)
        self.btn_kill.pack(side=tk.LEFT, padx=4)
        self.btn_restart = ttk.Button(bar, text="↻ Redémarrer", command=self.restart_server)
        self.btn_restart.pack(side=tk.LEFT, padx=4)

        self.status_dot = tk.Canvas(bar, width=14, height=14, bg=BG, highlightthickness=0)
        self.status_dot.pack(side=tk.RIGHT, padx=(6, 0))
        self._dot = self.status_dot.create_oval(2, 2, 12, 12, fill="#777777", outline="")
        ttk.Label(bar, textvariable=self.var_status, style="Status.TLabel").pack(side=tk.RIGHT)

    def _build_log(self, parent):
        filters = ttk.Frame(parent)
        filters.pack(fill=tk.X, pady=(0, 4))
        for tag, label, color in CATEGORIES:
            box = tk.Checkbutton(filters, text=label, variable=self.filters[tag], command=self._refilter,
                                 bg=BG, fg=color, selectcolor=BG_ALT, activebackground=BG,
                                 activeforeground=color, highlightthickness=0, bd=0)
            box.pack(side=tk.LEFT, padx=(0, 6))

        tools = ttk.Frame(parent)
        tools.pack(fill=tk.X, pady=(0, 4))
        ttk.Label(tools, text="Recherche").pack(side=tk.LEFT)
        search = ttk.Entry(tools, textvariable=self.var_search, width=30)
        search.pack(side=tk.LEFT, padx=4)
        self.var_search.trace_add("write", lambda *_: self._refilter())
        ttk.Checkbutton(tools, text="Défilement auto", variable=self.var_autoscroll).pack(side=tk.LEFT, padx=6)
        ttk.Checkbutton(tools, text="Heures", variable=self.var_timestamps,
                        command=self._refilter).pack(side=tk.LEFT, padx=6)
        ttk.Button(tools, text="Enregistrer…", command=self._save_log).pack(side=tk.RIGHT)
        ttk.Button(tools, text="Effacer", command=self._clear_log).pack(side=tk.RIGHT, padx=4)

        frame = ttk.Frame(parent)
        frame.pack(fill=tk.BOTH, expand=True)
        self.log = tk.Text(frame, bg="#121212", fg=FG, insertbackground=FG, wrap=tk.WORD,
                           font=("TkFixedFont", 10), relief=tk.FLAT, padx=6, pady=4, state=tk.DISABLED)
        scroll = ttk.Scrollbar(frame, command=self.log.yview)
        self.log.configure(yscrollcommand=scroll.set)
        scroll.pack(side=tk.RIGHT, fill=tk.Y)
        self.log.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        for tag, color in CATEGORY_COLORS.items():
            self.log.tag_configure(tag, foreground=color)
        self.log.tag_configure("time", foreground="#5c5c5c")
        self.log.tag_configure("match", background="#4a4a00")

        prompt = ttk.Frame(parent)
        prompt.pack(fill=tk.X, pady=(6, 0))
        ttk.Label(prompt, text="›", font=("TkFixedFont", 14, "bold"), foreground=ACCENT).pack(side=tk.LEFT)
        self.entry_command = ttk.Combobox(prompt, textvariable=self.var_command, values=COMMAND_NAMES,
                                          font=("TkFixedFont", 11))
        self.entry_command.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=6)
        self.entry_command.bind("<Return>", lambda _: self._send_prompt())
        self.entry_command.bind("<Up>", self._history_up)
        self.entry_command.bind("<Down>", self._history_down)
        self.entry_command.bind("<Tab>", self._complete)
        ttk.Button(prompt, text="Envoyer", command=self._send_prompt).pack(side=tk.LEFT)
        self.entry_command.focus_set()

    def _build_side(self, parent):
        quick = ttk.LabelFrame(parent, text="Commandes", padding=6)
        quick.pack(fill=tk.X)
        for i, (name, arg, desc) in enumerate(c for c in COMMANDS if not c[1] or c[0] == "stats"):
            style = "Danger.TButton" if name == "quit" else "TButton"
            command = self.stop_server if name == "quit" else (lambda n=name: self.send(n))
            button = ttk.Button(quick, text=name, style=style, command=command)
            button.grid(row=0, column=i, sticky="ew", padx=2)
            self._tooltip(button, f"{name} — {desc}")
            quick.columnconfigure(i, weight=1)

        player = ttk.LabelFrame(parent, text="Joueur / compte", padding=6)
        player.pack(fill=tk.X, pady=(6, 0))
        self.combo_user = ttk.Combobox(player, textvariable=self.var_user)
        self.combo_user.grid(row=0, column=0, columnspan=4, sticky="ew", pady=(0, 4))
        for i, (name, style) in enumerate((("stats", "TButton"), ("kick", "Danger.TButton"),
                                           ("ban", "Danger.TButton"), ("unban", "Go.TButton"))):
            ttk.Button(player, text=name, style=style,
                       command=lambda n=name: self._user_command(n)).grid(row=1, column=i, sticky="ew", padx=2)
            player.columnconfigure(i, weight=1)

        say = ttk.LabelFrame(parent, text="Message à tous les joueurs (say)", padding=6)
        say.pack(fill=tk.X, pady=(6, 0))
        entry = ttk.Entry(say, textvariable=self.var_say)
        entry.pack(side=tk.LEFT, fill=tk.X, expand=True)
        entry.bind("<Return>", lambda _: self._say())
        ttk.Button(say, text="Envoyer", command=self._say).pack(side=tk.LEFT, padx=(4, 0))

        stats = ttk.LabelFrame(parent, text="Réseau", padding=6)
        stats.pack(fill=tk.X, pady=(6, 0))
        rows = [("Paquets envoyés", "psent"), ("Octets envoyés", "bsent"), ("Taille moy. envoi", "avgsent"),
                ("Paquets reçus", "precv"), ("Octets reçus", "brecv"), ("Taille moy. réception", "avgrecv"),
                ("Uptime", "uptime"), ("Lignes de log", "lines")]
        for i, (label, key) in enumerate(rows):
            ttk.Label(stats, text=label).grid(row=i // 2, column=(i % 2) * 2, sticky="w", padx=(0, 6))
            ttk.Label(stats, textvariable=self.stats_vars[key], style="Stat.TLabel").grid(
                row=i // 2, column=(i % 2) * 2 + 1, sticky="w", padx=(0, 16))

        refresh = ttk.Frame(parent)
        refresh.pack(fill=tk.X, pady=(6, 0))
        ttk.Checkbutton(refresh, text=f"Rafraîchir rooms/joueurs/stats toutes les {REFRESH_MS // 1000} s",
                        variable=self.var_autorefresh).pack(side=tk.LEFT)
        ttk.Button(refresh, text="↻", width=3, command=lambda: self._refresh(silent=False)).pack(side=tk.RIGHT)

        notebook = ttk.Notebook(parent)
        notebook.pack(fill=tk.BOTH, expand=True, pady=(6, 0))
        self.tree_players = self._tree(notebook, "Joueurs", (("user", "Joueur", 130), ("room", "Room", 60),
                                                            ("seat", "Siège", 60), ("addr", "IP:port", 150)))
        self.tree_rooms = self._tree(notebook, "Rooms", (("room", "Room", 80), ("players", "Joueurs", 90),
                                                        ("level", "Niveau", 80)))
        self.tree_scores = self._tree(notebook, "Scores", (("rank", "#", 40), ("user", "Joueur", 160),
                                                          ("score", "Score", 100)))
        accounts_tab = self._tree(notebook, "Comptes", (("user", "Compte", 150), ("admin", "Admin", 60),
                                                       ("banned", "Banni", 60), ("best", "Meilleur score", 110)))
        self.tree_accounts = accounts_tab
        for tree, column in ((self.tree_players, 0), (self.tree_scores, 1), (self.tree_accounts, 0)):
            tree.bind("<<TreeviewSelect>>", lambda _e, t=tree, c=column: self._select_user(t, c))
            tree.bind("<Button-3>", lambda e, t=tree, c=column: self._context_menu(e, t, c))
        self.tree_accounts.tag_configure("banned", foreground="#ff5f5f")
        self.tree_accounts.tag_configure("admin", foreground="#ffd75f")

        bottom = ttk.Frame(self.tree_accounts.master)
        bottom.pack(fill=tk.X, side=tk.BOTTOM, pady=(4, 0))
        ttk.Entry(bottom, textvariable=self.var_accounts).pack(side=tk.LEFT, fill=tk.X, expand=True)
        ttk.Button(bottom, text="Recharger", command=self._load_accounts).pack(side=tk.LEFT, padx=(4, 0))
        ttk.Button(self.tree_scores.master, text="Charger les scores",
                   command=lambda: self.send("scores")).pack(side=tk.BOTTOM, fill=tk.X, pady=(4, 0))

    def _tree(self, notebook, title, columns):
        frame = ttk.Frame(notebook, padding=4)
        notebook.add(frame, text=title)
        tree = ttk.Treeview(frame, columns=[c[0] for c in columns], show="headings", selectmode="browse")
        for key, label, width in columns:
            tree.heading(key, text=label, command=lambda k=key, t=tree: self._sort(t, k))
            tree.column(key, width=width, anchor=tk.W)
        scroll = ttk.Scrollbar(frame, command=tree.yview)
        tree.configure(yscrollcommand=scroll.set)
        scroll.pack(side=tk.RIGHT, fill=tk.Y)
        tree.pack(fill=tk.BOTH, expand=True)
        return tree

    def _tooltip(self, widget, text):
        tip = {"win": None}

        def show(_event):
            win = tk.Toplevel(widget)
            win.wm_overrideredirect(True)
            win.geometry(f"+{widget.winfo_rootx()}+{widget.winfo_rooty() + widget.winfo_height() + 2}")
            tk.Label(win, text=text, bg="#333333", fg=FG, padx=6, pady=2).pack()
            tip["win"] = win

        def hide(_event):
            if tip["win"]:
                tip["win"].destroy()
                tip["win"] = None
        widget.bind("<Enter>", show)
        widget.bind("<Leave>", hide)

    # ------------------------------------------------------------------ processus

    def start_server(self):
        if self._server.running:
            return
        binary = Path(self.var_binary.get()).expanduser()
        try:
            port = int(self.var_port.get())
            if not 1 <= port <= 65535:
                raise ValueError
        except ValueError:
            messagebox.showerror("Port invalide", "Le port doit être un nombre entre 1 et 65535.")
            return
        if not binary.is_file():
            messagebox.showerror("Binaire introuvable",
                                 f"{binary}\n\nCompile d'abord le serveur :\n"
                                 "cmake -S . -B build && cmake --build build")
            return
        try:
            # Lancé depuis le dossier du jeu : scripts/, scenes/, game.json y sont lus
            self._server.start(binary.resolve(), port, GAME_DIR)
        except OSError as error:
            messagebox.showerror("Échec du lancement", str(error))
            return
        self._started_at = time.monotonic()
        self._clear_tables()
        self._gui_log(f"serveur lancé (pid {self._server.pid}) : {binary} {port}")
        self._set_status("Démarrage…", "#ffd75f")
        self._update_buttons()

    def stop_server(self):
        if not self._server.running:
            return
        self._log_line("cmd", "> quit")
        self._server.stop()
        self._set_status("Arrêt…", "#ffd75f")

    def kill_server(self):
        if self._server.running and messagebox.askyesno("Tuer le serveur",
                                                        "Tuer le processus sans arrêt propre ?"):
            self._server.kill()

    def restart_server(self):
        if not self._server.running:
            self.start_server()
            return
        self._restart_pending = True
        self.stop_server()

    def _on_exit(self, code):
        self._gui_log(f"serveur arrêté (code {code})", "error" if code not in (0, None) else "gui")
        self._set_status("Arrêté" if code == 0 else f"Arrêté (code {code})", "#777777" if code == 0 else "#ff5f5f")
        self._started_at = None
        self._update_buttons()
        if getattr(self, "_restart_pending", False):
            self._restart_pending = False
            self.after(300, self.start_server)

    def _update_buttons(self):
        running = self._server.running
        self.btn_start.state(["disabled"] if running else ["!disabled"])
        for button in (self.btn_stop, self.btn_kill):
            button.state(["!disabled"] if running else ["disabled"])

    def _set_status(self, text, color):
        self.var_status.set(text)
        self.status_dot.itemconfigure(self._dot, fill=color)

    # ------------------------------------------------------------------ commandes

    def send(self, line, silent=False):
        line = line.strip()
        if not line:
            return
        if not self._server.running:
            if not silent:
                self._gui_log("le serveur n'est pas lancé", "error")
            return
        if line.split()[0] == "quit":
            self.stop_server()
            return
        command = line.split()[0]
        if command == "players":
            self._players_pending = True
        elif command == "rooms":
            self._rooms_pending = True
        elif command == "scores":
            self._scores_pending = True
        # Une commande tapée à la main n'est jamais cachée
        self._silent_until = time.monotonic() + SILENT_WINDOW if silent else 0.0
        if not silent:
            self._log_line("cmd", "> " + line)
        if not self._server.send(line):
            self._gui_log("impossible d'écrire sur l'entrée du serveur", "error")

    def _send_prompt(self):
        line = self.var_command.get().strip()
        if not line:
            return
        if not self._history or self._history[-1] != line:
            self._history.append(line)
        self._history_pos = len(self._history)
        self.var_command.set("")
        self.send(line)

    def _history_up(self, _event):
        if self._history and self._history_pos > 0:
            self._history_pos -= 1
            self.var_command.set(self._history[self._history_pos])
            self.entry_command.icursor(tk.END)
        return "break"

    def _history_down(self, _event):
        if self._history_pos < len(self._history) - 1:
            self._history_pos += 1
            self.var_command.set(self._history[self._history_pos])
        else:
            self._history_pos = len(self._history)
            self.var_command.set("")
        self.entry_command.icursor(tk.END)
        return "break"

    def _complete(self, _event):
        """Tab : complète la commande, puis le nom du joueur."""
        text = self.var_command.get()
        parts = text.split(" ")
        if len(parts) == 1:
            matches = [c for c in COMMAND_NAMES if c.startswith(parts[0])]
            suffix = " "
        elif len(parts) == 2 and parts[0] in ("stats", "kick", "ban", "unban"):
            matches = [u for u in self._known_users() if u.startswith(parts[1])]
            parts = parts[:1] + [""]
            suffix = ""
        else:
            return "break"
        if len(matches) == 1:
            self.var_command.set(" ".join(parts[:-1] + [matches[0]]).lstrip() + suffix)
        elif matches:
            self._gui_log("  ".join(matches))
        self.entry_command.icursor(tk.END)
        return "break"

    def _user_command(self, command):
        user = self.var_user.get().strip()
        if command == "stats" and not user:
            self.send("stats")
            return
        if not user:
            self._gui_log(f"{command} : choisis d'abord un joueur", "error")
            return
        if " " in user:
            self._gui_log("un nom de joueur ne contient pas d'espace", "error")
            return
        if command == "ban" and not messagebox.askyesno("Bannir", f"Bannir le compte « {user} » ?"):
            return
        self.send(f"{command} {user}")
        if command in ("ban", "unban"):
            self.after(500, self._load_accounts)

    def _say(self):
        text = self.var_say.get().strip()
        if not text:
            return
        if not all(32 <= ord(c) < 127 for c in text):
            if not messagebox.askyesno("Caractères refusés",
                                       "Le serveur n'accepte que l'ASCII imprimable (pas d'accents).\n"
                                       "Envoyer quand même ?"):
                return
        self.send("say " + text)
        self.var_say.set("")

    def _refresh(self, silent=True):
        for command in ("players", "rooms", "stats"):
            self.send(command, silent=silent)

    def _auto_refresh(self):
        if self.var_autorefresh.get() and self._server.running:
            self._refresh(silent=True)
        self.after(REFRESH_MS, self._auto_refresh)

    # ------------------------------------------------------------------ sorties du serveur

    def _poll(self):
        try:
            for _ in range(500):
                kind, payload = self._events.get_nowait()
                if kind == "exit":
                    self._on_exit(payload)
                else:
                    self._on_line(payload, kind == "err")
        except queue.Empty:
            pass
        self.after(POLL_MS, self._poll)

    def _on_line(self, line, is_err):
        self._line_count += 1
        self.stats_vars["lines"].set(str(self._line_count))
        silent = time.monotonic() < self._silent_until and any(r.match(line) for r in SILENT_RE)
        self._parse(line)
        if silent:
            return
        if is_err:
            category = "error"
        else:
            match = TAG_RE.match(line)
            if match:
                category = "room" if match.group(1).startswith("room") else match.group(1)
            elif line.startswith("  "):
                category = self._last_category  # suite d'une ligne multiple (help, stats <user>)
            else:
                category = "other"
        self._last_category = category
        self._log_line(category, line)

    def _parse(self, line):
        if LISTENING_RE.match(line):
            self._set_status(f"En ligne — port {LISTENING_RE.match(line).group(1)}", "#5fd75f")
            self.after(300, lambda: self._refresh(silent=True))
            return
        match = PLAYER_RE.match(line)
        if match:
            if self._players_pending:
                self._clear(self.tree_players)
                self._players_pending = False
            room, seat, user, addr = match.groups()
            self.tree_players.insert("", tk.END, values=(user, room, seat, addr))
            self._update_user_list()
            return
        match = ROOM_RE.match(line)
        if match:
            if self._rooms_pending:
                self._clear(self.tree_rooms)
                self._rooms_pending = False
            room, count, maximum, level = match.groups()
            self.tree_rooms.insert("", tk.END, values=(room, f"{count}/{maximum}", level))
            return
        if line == "[admin] no connected player":
            self._clear(self.tree_players)
            self._players_pending = False
            self._update_user_list()
            return
        if line == "[admin] no open room":
            self._clear(self.tree_rooms)
            self._rooms_pending = False
            return
        match = SCORE_RE.match(line)
        if match:
            if self._scores_pending:
                self._clear(self.tree_scores)
                self._scores_pending = False
            self.tree_scores.insert("", tk.END, values=match.groups())
            return
        match = STATS_RE.match(line)
        if match:
            psent, bsent, precv, brecv = match.groups()
            self.stats_vars["psent"].set(psent)
            self.stats_vars["bsent"].set(human_bytes(bsent))
            self.stats_vars["precv"].set(precv)
            self.stats_vars["brecv"].set(human_bytes(brecv))
            return
        match = AVERAGE_RE.match(line)
        if match:
            self.stats_vars["avgsent"].set(match.group(1) + " o")
            self.stats_vars["avgrecv"].set(match.group(2) + " o")
            return
        if ROOM_EVENT_RE.match(line) and self.var_autorefresh.get():
            self.after(200, lambda: self._refresh(silent=True))
        elif re.match(r"^\[(accounts|admin)\] (un)?banned |^\[accounts\] registered ", line):
            self.after(300, self._load_accounts)

    # ------------------------------------------------------------------ journal

    def _log_line(self, category, text):
        stamp = datetime.now().strftime("%H:%M:%S")
        self._log_entries.append((stamp, category, text))
        if len(self._log_entries) > MAX_LOG_LINES:
            del self._log_entries[: len(self._log_entries) - MAX_LOG_LINES]
            self.log.configure(state=tk.NORMAL)
            self.log.delete("1.0", "2.0")
            self.log.configure(state=tk.DISABLED)
        if self._visible(category, text):
            self._insert(stamp, category, text)
            if self.var_autoscroll.get():
                self.log.see(tk.END)

    def _gui_log(self, text, category="gui"):
        self._log_line(category, "[gui] " + text)

    def _visible(self, category, text):
        if not self.filters[category].get():
            return False
        needle = self.var_search.get().strip().lower()
        return not needle or needle in text.lower()

    def _insert(self, stamp, category, text):
        self.log.configure(state=tk.NORMAL)
        if self.var_timestamps.get():
            self.log.insert(tk.END, stamp + " ", "time")
        start = self.log.index("end-1c")
        self.log.insert(tk.END, text + "\n", category)
        needle = self.var_search.get().strip()
        if needle:
            pos = start
            while True:
                pos = self.log.search(needle, pos, stopindex=tk.END, nocase=True)
                if not pos:
                    break
                end = f"{pos}+{len(needle)}c"
                self.log.tag_add("match", pos, end)
                pos = end
        self.log.configure(state=tk.DISABLED)

    def _refilter(self):
        self.log.configure(state=tk.NORMAL)
        self.log.delete("1.0", tk.END)
        self.log.configure(state=tk.DISABLED)
        for stamp, category, text in self._log_entries:
            if self._visible(category, text):
                self._insert(stamp, category, text)
        self.log.see(tk.END)

    def _clear_log(self):
        self._log_entries.clear()
        self._refilter()

    def _save_log(self):
        path = filedialog.asksaveasfilename(defaultextension=".log", initialfile=
                                            datetime.now().strftime("rtype_server_%Y%m%d_%H%M%S.log"))
        if not path:
            return
        with open(path, "w", encoding="utf-8") as file:
            for stamp, _, text in self._log_entries:
                file.write(f"{stamp} {text}\n")
        self._gui_log(f"journal enregistré dans {path}")

    # ------------------------------------------------------------------ tableaux

    def _clear(self, tree):
        tree.delete(*tree.get_children())

    def _clear_tables(self):
        for tree in (self.tree_players, self.tree_rooms):
            self._clear(tree)

    def _sort(self, tree, key):
        rows = [(tree.set(item, key), item) for item in tree.get_children("")]
        descending = getattr(tree, "_sort_desc", {}).get(key, False)
        rows.sort(key=lambda r: (0, int(r[0])) if r[0].isdigit() else (1, r[0].lower()), reverse=descending)
        for index, (_, item) in enumerate(rows):
            tree.move(item, "", index)
        tree._sort_desc = {key: not descending}

    def _load_accounts(self):
        self._clear(self.tree_accounts)
        path = Path(self.var_accounts.get()).expanduser()
        try:
            with open(path, encoding="utf-8") as file:
                accounts = json.load(file).get("accounts", [])
        except (OSError, ValueError) as error:
            self._gui_log(f"comptes illisibles ({path}) : {error}", "error")
            return
        for account in sorted(accounts, key=lambda a: a.get("username", "").lower()):
            tags = ("banned",) if account.get("banned") else ("admin",) if account.get("admin") else ()
            self.tree_accounts.insert("", tk.END, tags=tags, values=(
                account.get("username", "?"), "oui" if account.get("admin") else "",
                "OUI" if account.get("banned") else "", account.get("best_score", 0)))
        self._update_user_list()

    def _known_users(self):
        users = {self.tree_players.set(i, "user") for i in self.tree_players.get_children()}
        users |= {self.tree_accounts.set(i, "user") for i in self.tree_accounts.get_children()}
        return sorted(users, key=str.lower)

    def _update_user_list(self):
        self.combo_user.configure(values=self._known_users())

    def _select_user(self, tree, column):
        selection = tree.selection()
        if selection:
            self.var_user.set(tree.item(selection[0], "values")[column])

    def _context_menu(self, event, tree, column):
        item = tree.identify_row(event.y)
        if not item:
            return
        tree.selection_set(item)
        user = tree.item(item, "values")[column]
        self.var_user.set(user)
        menu = tk.Menu(self, tearoff=0, bg=BG_ALT, fg=FG, activebackground="#2f5f8f")
        menu.add_command(label=f"stats {user}", command=lambda: self._user_command("stats"))
        menu.add_command(label=f"kick {user}", command=lambda: self._user_command("kick"))
        menu.add_separator()
        menu.add_command(label=f"ban {user}", command=lambda: self._user_command("ban"))
        menu.add_command(label=f"unban {user}", command=lambda: self._user_command("unban"))
        menu.tk_popup(event.x_root, event.y_root)

    # ------------------------------------------------------------------ divers

    def _tick(self):
        if self._started_at is not None:
            seconds = int(time.monotonic() - self._started_at)
            self.stats_vars["uptime"].set(f"{seconds // 3600:02d}:{seconds // 60 % 60:02d}:{seconds % 60:02d}")
        self.after(1000, self._tick)

    def _browse_binary(self):
        path = filedialog.askopenfilename(initialdir=str(REPO_ROOT), title="Binaire du serveur")
        if path:
            self.var_binary.set(path)

    def _on_close(self):
        if self._server.running:
            if not messagebox.askyesno("Quitter", "Le serveur tourne encore. L'arrêter et quitter ?"):
                return
            self._server.send("quit")
            deadline = time.monotonic() + 3.0
            while self._server.running and time.monotonic() < deadline:
                time.sleep(0.05)
            self._server.kill()
        self.destroy()


def main():
    parser = argparse.ArgumentParser(description="Panneau graphique du serveur R-Type")
    parser.add_argument("--server", type=Path, default=DEFAULT_SERVER, help="chemin de r-type_server")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="port UDP (4242 par défaut)")
    parser.add_argument("--accounts", type=Path, default=DEFAULT_ACCOUNTS, help="base de comptes (lecture seule)")
    parser.add_argument("--autostart", action="store_true", help="lance le serveur à l'ouverture")
    args = parser.parse_args()
    try:
        app = ServerGui(args)
    except tk.TclError as error:
        sys.exit(f"Impossible d'ouvrir une fenêtre : {error}")
    app.mainloop()


if __name__ == "__main__":
    main()
