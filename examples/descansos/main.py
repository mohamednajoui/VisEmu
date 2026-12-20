from time import monotonic


def start(api, settings):
    global game, elapsed, last_frame, interval, pause
    game = api
    elapsed = 0.0
    last_frame = monotonic()
    interval = settings["minutes"] * 60
    pause = settings["pause"]


def on_frame():
    global elapsed, last_frame
    now = monotonic()
    delta = now - last_frame
    last_frame = now
    # Los menús y las pausas dejan de publicar cuadros.
    if delta < 0.5:
        elapsed += delta
    if elapsed >= interval:
        elapsed = 0.0
        if pause:
            game.system.pause()
        game.ui.toast("Es hora de descansar un momento.", "Descanso", duration=6.0)
