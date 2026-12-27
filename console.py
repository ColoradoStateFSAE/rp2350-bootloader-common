# Adds "pio run -t console", which runs custom_console_command from platformio.ini
Import("env")

env.AddCustomTarget(
    name="console",
    dependencies=None,
    actions=env.GetProjectOption("custom_console_command").strip(),
    title="Console",
    description="Show CAN.print() text",
)
