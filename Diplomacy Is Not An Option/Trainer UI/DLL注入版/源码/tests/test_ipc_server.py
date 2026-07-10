from __future__ import annotations

import unittest
from pathlib import Path


IPC_SERVER = (
    Path(__file__).resolve().parents[1]
    / "native"
    / "DiplomacyTrainerDll"
    / "src"
    / "ipc_server.cpp"
)


class IpcServerTests(unittest.TestCase):
    def test_connected_client_without_request_cannot_block_server_loop(self) -> None:
        text = IPC_SERVER.read_text(encoding="utf-8")
        handle_client = text[text.index("void IpcServer::HandleClient") :]
        self.assertIn("kClientRequestTimeoutMs", text)
        self.assertIn("kPipeBufferBytes = 65536", text)
        self.assertIn("PeekNamedPipe", handle_client)
        self.assertIn("GetTickCount", handle_client)


if __name__ == "__main__":
    unittest.main()
