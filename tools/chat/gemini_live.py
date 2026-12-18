"""Voice-only Google Live sessions. Key and audio stay out of the logs."""
import asyncio
import ctypes as ct
import os
from pathlib import Path
import re
import threading
import time

# Windows user-bound DPAPI. No key in the app image, config or CLI arguments.
def protect(data, decrypt=False):
    class Blob(ct.Structure):
        _fields_ = [('size', ct.c_uint32), ('data', ct.c_void_p)]
    buf = ct.create_string_buffer(data)
    src, dst = Blob(len(data), ct.addressof(buf)), Blob()
    lib = ct.windll.crypt32
    fn = lib.CryptUnprotectData if decrypt else lib.CryptProtectData
    if not fn(ct.byref(src), None, None, None, None, 1, ct.byref(dst)):
        raise ct.WinError()
    try:
        return ct.string_at(dst.data, dst.size)
    finally:
        ct.windll.kernel32.LocalFree(ct.c_void_p(dst.data))


def keyfile():
    return Path(os.environ["LOCALAPPDATA"]) / "Puglik" / "live.dpapi"


def proxy():
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\Windows\CurrentVersion\Internet Settings") as k:
            address = winreg.QueryValueEx(k, "ProxyServer")[0]
            if winreg.QueryValueEx(k, "ProxyEnable")[0] and re.fullmatch(r"127\.0\.0\.1:\d+", address):
                for name in ("HTTPS_PROXY", "WSS_PROXY"):
                    os.environ.setdefault(name, "http://" + address)
    except OSError:
        pass


class LiveRoom:
    def __init__(self):
        self.loop = asyncio.new_event_loop()
        self.session = self.client = self.handle = self.expiry = None
        self.last = 0
        threading.Thread(target=self.loop.run_forever, daemon=True).start()

    async def close(self):
        if self.expiry:
            self.expiry.cancel()
            self.expiry = None
        handle, client = self.handle, self.client
        self.handle = self.session = self.client = None
        try:
            if handle:
                await handle.__aexit__(None, None, None)
        finally:
            if client:
                await client.aio.aclose()
                client.close()

    async def connect(self):
        from google import genai
        proxy()
        self.client = genai.Client(api_key=protect(keyfile().read_bytes(), True).decode(),
                                   http_options={"api_version":"v1beta"})
        config = {"response_modalities":["AUDIO"], "output_audio_transcription":{},
                  "input_audio_transcription":{}, "realtime_input_config":{
                      "automatic_activity_detection":{"disabled":True}}}
        handle = self.client.aio.live.connect(model="gemini-4-live", config=config)
        self.session = await handle.__aenter__()
        self.handle = handle

    async def turn(self, pcm, emit, fresh):
        from google.genai import types
        import audioop
        if not 8000 <= len(pcm) <= 320000 or len(pcm) % 2:
            raise ValueError()
        if self.expiry:
            self.expiry.cancel()
        if fresh or time.monotonic() - self.last > 60:
            await self.close()
        if self.session is None:
            await self.connect()
        session = self.session
        question, answer = [], []
        state, size = None, 0
        await session.send_realtime_input(activity_start=types.ActivityStart())
        for i in range(0, len(pcm), 3200):
            await session.send_realtime_input(audio=types.Blob(
                data=pcm[i:i+3200], mime_type="audio/pcm;rate=16000"))
        await session.send_realtime_input(activity_end=types.ActivityEnd())
        async for msg in session.receive():
            body = msg.server_content
            if not body:
                continue
            if body.input_transcription:
                question.append(body.input_transcription.text or "")
            if body.output_transcription:
                answer.append(body.output_transcription.text or "")
            if body.model_turn:
                for part in body.model_turn.parts or []:
                    if part.inline_data and part.inline_data.data:
                        data, state = audioop.ratecv(part.inline_data.data, 2, 1, 24000, 16000, state, 1, 1)
                        block = audioop.lin2ulaw(data, 2)[:320000-size]
                        if block:
                            emit(block)
                            size += len(block)
            if body.turn_complete or size >= 320000:
                break
        if not size:
            raise RuntimeError("No audio")
        text = "Ты\n" + "".join(question) + "\n\nGemini Live\n" + "".join(answer)
        if size >= 320000:
            text += "\n… Лимит 20 с"
            await self.close()
        else:
            self.last = time.monotonic()
            self.expiry = self.loop.call_later(60, lambda: self.loop.create_task(self.close()))
        return text

    async def guarded(self, *args):
        try:
            return await asyncio.wait_for(self.turn(*args), 35)
        except BaseException:
            await self.close()
            raise

    def ask(self, pcm, emit, fresh):
        f = asyncio.run_coroutine_threadsafe(self.guarded(pcm, emit, fresh), self.loop)
        try:
            return f.result(40)
        finally:
            if not f.done():
                f.cancel()


if __name__ == "__main__":
    from getpass import getpass
    value = getpass("Google AI Studio API key: ").strip()
    if not value:
        raise SystemExit(1)
    keyfile().parent.mkdir(parents=True, exist_ok=True)
    keyfile().write_bytes(protect(value.encode()))
    print("Saved for the current Windows user.")
