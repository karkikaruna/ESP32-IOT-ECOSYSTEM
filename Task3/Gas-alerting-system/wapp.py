import argparse
import platform
import time
import pyautogui


pyautogui.FAILSAFE = True
pyautogui.PAUSE = 0.4

SYSTEM = platform.system()
MOD = "command" if SYSTEM == "Darwin" else "ctrl"

CALL_BUTTON_IMG = "call_button.png"
VIDEO_BUTTON_IMG = "video_button.png"

def open_whatsapp():
    """Launch WhatsApp Desktop."""

    if SYSTEM == "Darwin":
        pyautogui.hotkey("command", "space")
    else:
        pyautogui.press("win")

    time.sleep(1)
    pyautogui.write("WhatsApp", interval=0.05)
    time.sleep(1)
    pyautogui.press("enter")

    time.sleep(4)


def search_number(number):
    """Search and open a WhatsApp chat."""

    pyautogui.hotkey(MOD, "f")
    time.sleep(1)

    pyautogui.hotkey(MOD, "a")
    pyautogui.press("backspace")

    pyautogui.write(number, interval=0.08)
    time.sleep(2)

    pyautogui.press("down")
    time.sleep(0.5)
    pyautogui.press("enter")

    time.sleep(2)



def click_image(image, timeout=10, confidence=0.8):
    """Find an image on screen and click its center."""

    end = time.time() + timeout

    while time.time() < end:

        try:
            position = pyautogui.locateCenterOnScreen(
                image,
                confidence=confidence
            )

        except pyautogui.ImageNotFoundException:
            position = None

        if position:
            pyautogui.click(position)
            return True

        time.sleep(0.5)

    return False


def make_call(number, call_type="audio"):
    """Start an audio or video call."""

    print("\nStarting WhatsApp", call_type, "call...")
    print("Number:", number)

    time.sleep(3)

    open_whatsapp()
    search_number(number)

    if call_type == "audio":
        button_image = CALL_BUTTON_IMG

    elif call_type == "video":
        button_image = VIDEO_BUTTON_IMG

    else:
        print("Invalid call type!")
        return False

    if click_image(button_image):

        print("\nWhatsApp", call_type, "call initiated!")
        return True

    else:

        print("\nCould not find:", button_image)
        print("Check your screenshot and WhatsApp window.")

        return False


def audioCall(number):
    """Start a WhatsApp audio call."""

    return make_call(number, "audio")



def videoCall(number):
    """Start a WhatsApp video call."""

    return make_call(number, "video")

def audioCall(number):
    """Start a WhatsApp audio call."""
    return make_call(number, "audio")



if __name__ == "__main__":

    parser = argparse.ArgumentParser(
        description="WhatsApp Audio and Video Call Automation"
    )

    parser.add_argument(
        "number",
        help="Phone number with country code"
    )

    parser.add_argument(
        "--video",
        action="store_true",
        help="Start a video call instead of audio"
    )

    args = parser.parse_args()

    if args.video:
        videoCall(args.number)
    else:
        audioCall(args.number)