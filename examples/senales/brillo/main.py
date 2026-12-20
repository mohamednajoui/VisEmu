def read(api, settings):
    return round(api.video.get_frame_luminance() * 100 / 255)
