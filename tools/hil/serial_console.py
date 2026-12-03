"""Accesso alla console USB CDC della board per i test HIL e gli script di provisioning.

REGOLA: RTS non deve MAI essere alto; si usa DTR=1 e RTS=0, impostati PRIMA di open().

Perche': la console USB CDC di IDF interpreta le linee di controllo come l'auto-reset di esptool
(components/esp_usb_cdc_rom_console/usb_console.c, funzione esp_usb_console_cdc_acm_cb). Su un fronte
di discesa di RTS, con DTR=1 accoda REBOOT_BOOTLOADER (download mode), con DTR=0 REBOOT_NORMAL; il
riavvio parte dopo circa 50 ms. pyserial su Windows apre la porta con RTS alto: impostare rts=False
DOPO open() crea il fronte di discesa e fa ripartire la board in download mode (il PID 303A:0002 e'
uguale a quello dell'app, quindi sembra solo "muta"). Anche chiudere la porta con RTS alto puo'
riavviare la board. Vedi kb/troubleshooting/console-muta-riavvio-da-rts.md.
"""
import time

import serial
import serial.tools.list_ports as list_ports

ESPRESSIF_VID = 0x303A


def find_port(serial_number=None):
    """Restituisce il nome della porta con VID 303A (opzionalmente con quel numero di serie), o None."""
    for p in list_ports.comports():
        if p.vid == ESPRESSIF_VID and (serial_number is None or p.serial_number == serial_number):
            return p.device
    return None


def open_console(port, timeout=0.2, baudrate=115200, settle=0.5):
    """Apre la console con DTR=1, RTS=0 impostati prima di open(); poi svuota il buffer di ingresso.

    Nei primi istanti dopo l'apertura alcuni byte si perdono: si attende `settle` secondi.
    """
    s = serial.Serial()
    s.port = port
    s.baudrate = baudrate
    s.timeout = timeout
    s.dtr = True
    s.rts = False
    s.open()
    time.sleep(settle)
    s.reset_input_buffer()
    return s


def command(s, cmd, timeout=2.0):
    """Invia una riga e restituisce la prima riga `OK` o `ERR ...`, ignorando quelle che iniziano con `#`.

    Restituisce None se non arriva alcuna risposta entro `timeout`.
    """
    s.write(cmd.encode() + b"\n")
    s.flush()
    end = time.time() + timeout
    buf = b""
    while time.time() < end:
        buf += s.read(256)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            text = line.decode("utf-8", "replace").strip()
            if text and not text.startswith("#") and (text == "OK" or text.startswith("ERR")):
                return text
    return None
