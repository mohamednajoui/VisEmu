def start(api, settings):
    global system, previous, applied
    system = api.system
    previous = system.get_speed()
    system.set_speed(settings["speed"] / 100)
    applied = system.get_speed()


def stop():
    if system.get_speed() == applied:
        system.set_speed(previous)
