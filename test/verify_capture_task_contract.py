from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


def read(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8")


class CaptureTaskContractTest(unittest.TestCase):
    def test_receives_capture_credentials_and_trigger_over_uart(self) -> None:
        serial = read("src/serial_cmd.cpp")
        header = read("src/serial_cmd.h")
        self.assertIn("pollSerial()", serial)
        self.assertIn("COMMAND_SERIAL.available()", serial)
        self.assertIn("case 'U':", serial)
        self.assertIn("case 'K':", serial)
        self.assertIn("case 'C':", serial)
        self.assertIn("U<url>", header)
        self.assertIn("K<token>", header)

    def test_rejects_incomplete_or_parallel_serial_capture(self) -> None:
        serial = read("src/serial_cmd.cpp")
        self.assertIn("g_capturePending || g_captureBusy", serial)
        self.assertIn("g_uploadUrl.length() == 0", serial)
        self.assertIn("g_uploadToken.length() == 0", serial)
        self.assertIn("g_capturePending = true", serial)

    def test_executes_queued_capture_outside_http_handler(self) -> None:
        main = read("src/main.cpp")
        self.assertIn("processPendingCaptureTask();", main)
        self.assertIn("captureAndUpload();", main)
        self.assertIn('g_uploadUrl = ""', main)
        self.assertIn('g_uploadToken = ""', main)

    def test_no_http_capture_task_endpoint_remains(self) -> None:
        server = read("src/web_server.cpp")
        self.assertNotIn('server.on("/capture-task"', server)
        self.assertNotIn('server.arg("plain")', server)

    def test_upload_token_remains_bound_to_backend_request(self) -> None:
        upload = read("src/http_upload.cpp")
        self.assertIn('urlWithPath += "token=" + g_uploadToken;', upload)

    def test_existing_stream_and_led_safety_contracts_remain(self) -> None:
        web_server = read("src/web_server.cpp")
        source = "\n".join(path.read_text(encoding="utf-8") for path in (ROOT / "src").glob("*.cpp"))
        config = read("src/config.h")
        self.assertIn('server.on("/stream"', web_server)
        self.assertIn("multipart/x-mixed-replace; boundary=frame", web_server)
        self.assertIn("takeStreamPhoto()", web_server)
        self.assertIn("<img src='/stream'", web_server)
        self.assertNotIn("LED_ON(", source)
        self.assertNotIn("digitalWrite(LED_PIN,HIGH)", source.replace(" ", ""))
        self.assertNotIn("#define LED_ON", config)


if __name__ == "__main__":
    unittest.main()
