"""MCP server and client in one process. pip install mcp   (tested with mcp 2.4.1)"""
import asyncio
import json
import logging

# ==== server
from mcp.server.mcpserver import MCPServer
from mcp.server.mcpserver.exceptions import ToolError

mcp = MCPServer("orders")
ORDERS = {"A1": {"status": "shipped", "amount": 40}}

@mcp.tool()
def get_order(order_id: str) -> dict:
    """Look up one order by id. Returns its status and amount."""
    if order_id not in ORDERS:
        raise ToolError(f"no order {order_id}; ids look like A1")
    return ORDERS[order_id]

@mcp.resource("policy://refunds")
def refund_policy() -> str:
    """Refund policy text."""
    return "Refunds within 30 days."

@mcp.prompt()
def triage(ticket: str) -> str:
    """Template a user can pick to triage a support ticket."""
    return f"Classify this ticket and suggest the next step:\n{ticket}"
# ==== end

# ==== client
from mcp.client import Client

async def demo():
    async with Client(mcp) as client:               # in-process; pass a URL for a remote server
        tools = (await client.list_tools()).tools
        ok = await client.call_tool("get_order", {"order_id": "A1"})
        bad = await client.call_tool("get_order", {"order_id": "ZZ"})
        return client.protocol_version, tools, ok, bad
# ==== end

if __name__ == "__main__":
    version, tools, ok, bad = asyncio.run(demo())
    assert version == "2026-07-28"
    assert [t.name for t in tools] == ["get_order"] and tools[0].input_schema["required"] == ["order_id"]
    assert not ok.is_error and json.loads(ok.content[0].text) == {"status": "shipped", "amount": 40}
    assert bad.is_error and "ids look like A1" in bad.content[0].text      # the model can read this and retry

    @mcp.tool()
    def crash() -> str:
        raise RuntimeError("password=hunter2")
    async def call_crash():
        async with Client(mcp) as client:
            return await client.call_tool("crash", {})
    logging.disable(logging.CRITICAL)
    hidden = asyncio.run(call_crash())
    assert hidden.is_error and "hunter2" not in hidden.content[0].text     # other exceptions are masked
    print("mcp: all tests passed")
