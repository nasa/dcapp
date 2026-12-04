#!/usr/bin/env python3
"""Write scene.xml: 1,000 live widgets where one in four uses a less common element.

Of every 20 grid cells, 15 are the ordinary cell from ../03-widgets-live/generate.py and one
each is an arc gauge, an image on a rounded frame, bars clipped by a stencil, a rotating
container and a blinking alarm. logic/logic.c changes the values, sweeps ANGLE and starts
the blinks.

scene.xml is committed; rerun this only to change the scene.
"""

import os

W, H = 1920, 1080
COLS, ROWS = 25, 40
CW, CH = W / COLS, H / ROWS
VALUES = 100

FRAME_FILL = "0.10 0.11 0.14 1"
FRAME_LINE = "0.35 0.38 0.45 1"
GREEN = "0.20 0.85 0.30 1"
RED = "0.90 0.25 0.20 1"
WHITE = "0.95 0.95 0.97 1"
DIM = "0.45 0.48 0.55 1"
AMBER = "1.00 0.70 0.15 1"


def frame(x, y, rounded=False):
    extra = ' Rounded="true"' if rounded else ""
    return f'            <Rectangle X="{x + 1:.2f}" Y="{y + 1:.2f}" Width="{CW - 2:.2f}" Height="{CH - 2:.2f}" FillColor="{FRAME_FILL}" LineColor="{FRAME_LINE}" LineWidth="1"{extra}/>\n'


def label(x, y, name):
    return f'            <Text X="{x + 26:.2f}" Y="{y + CH / 2:.2f}" Size="11" LocalAlignX="#_align_left_" LocalAlignY="#_align_middle_" FillColor="{WHITE}">@{name}(%6.1f)</Text>\n'


def cell(index):
    x, y = (index % COLS) * CW, (index // COLS) * CH
    name = f"V{index % VALUES:03d}"
    cx, cy = x + 12, y + CH / 2
    kind = index % 20

    if kind < 15:  # the ordinary live cell
        return (
            frame(x, y)
            + f'            <If Value="@{name}" Value2="0" Operator="#_if_gt_">\n'
            + "                <True>\n"
            + f'                    <Ellipse X="{x + 10:.2f}" Y="{cy:.2f}" Radius="5" FillColor="{GREEN}"/>\n'
            + "                </True>\n"
            + "                <False>\n"
            + f'                    <Ellipse X="{x + 10:.2f}" Y="{cy:.2f}" Radius="5" FillColor="{RED}"/>\n'
            + "                </False>\n"
            + "            </If>\n"
            + f'            <Text X="{x + 20:.2f}" Y="{cy:.2f}" Size="11" LocalAlignX="#_align_left_" LocalAlignY="#_align_middle_" FillColor="{WHITE}">@{name}(%7.2f)</Text>\n'
            + f'            <Line LineColor="{DIM}" LineWidth="1"><Vertex X="{x + 20:.2f}" Y="{y + 5:.2f}"/><Vertex X="{x + CW - 6:.2f}" Y="{y + 5:.2f}"/></Line>\n'
            + f'            <Polygon FillColor="{AMBER}"><Vertex X="{x + CW - 14:.2f}" Y="{y + CH - 6:.2f}"/><Vertex X="{x + CW - 6:.2f}" Y="{y + CH - 6:.2f}"/><Vertex X="{x + CW - 10:.2f}" Y="{y + CH - 13:.2f}"/></Polygon>\n'
        )
    if kind == 15:  # arc gauge with a dashed sweep
        return (
            frame(x, y)
            + f'            <Arc X="{cx:.2f}" Y="{cy:.2f}" Radius="9" Angle="@ANGLE" LineColor="{GREEN}" LineWidth="2" LinePattern="0xF0"/>\n'
            + label(x, y, name)
        )
    if kind == 16:  # image on a rounded frame
        return (
            frame(x, y, rounded=True)
            + f'            <Image File="$DCAPP_HOME/assets/circle.png" X="{x + 3:.2f}" Y="{y + 4:.2f}" Width="18" Height="18"/>\n'
            + label(x, y, name)
        )
    if kind == 17:  # two bars clipped to a circle
        return (
            frame(x, y)
            + "            <Stencil>\n"
            + f'                <StencilAdd><Ellipse X="{x + CW / 2:.2f}" Y="{cy:.2f}" Radius="11" FillColor="#_stencil_color_"/></StencilAdd>\n'
            + "                <StencilDraw>\n"
            + f'                    <Rectangle X="{x + 4:.2f}" Y="{y + 2:.2f}" Width="{CW - 8:.2f}" Height="{CH / 2 - 2:.2f}" FillColor="{RED}"/>\n'
            + f'                    <Rectangle X="{x + 4:.2f}" Y="{cy:.2f}" Width="{CW - 8:.2f}" Height="{CH / 2 - 2:.2f}" FillColor="{GREEN}"/>\n'
            + "                </StencilDraw>\n"
            + "            </Stencil>\n"
        )
    if kind == 18:  # rotating container holding a box and a dashed line
        return (
            frame(x, y)
            + f'            <Container X="{x + CW / 2 - 10:.2f}" Y="{y + 4:.2f}" Width="20" Height="18" Rotation="@ANGLE">\n'
            + f'                <Rectangle X="0" Y="0" Width="20" Height="18" LineColor="{AMBER}" LineWidth="1"/>\n'
            + f'                <Line LineColor="{WHITE}" LineWidth="1" LinePattern="0xAA"><Vertex X="0" Y="0"/><Vertex X="20" Y="18"/></Line>\n'
            + "            </Container>\n"
        )
    # blinking alarm
    return (
        frame(x, y)
        + '            <Blink Frequency="2" DutyCycle="0.5" Duration="0" FireBlink="@BLINK_TRIGGER">\n'
        + f'                <Rectangle X="{x + 4:.2f}" Y="{y + 4:.2f}" Width="{CW - 8:.2f}" Height="{CH - 8:.2f}" FillColor="{RED}"/>\n'
        + f'                <Text X="{x + CW / 2:.2f}" Y="{cy:.2f}" Size="11" LocalAlignX="#_align_center_" LocalAlignY="#_align_middle_" FillColor="{WHITE}">ALARM</Text>\n'
        + "            </Blink>\n"
    )


def main():
    variables = "".join(f'    <Variable Type="#_variable_double_" InitialValue="0">V{index:03d}</Variable>\n' for index in range(VALUES))
    body = "".join(cell(index) for index in range(COLS * ROWS))
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "scene.xml"), "w") as file:
        file.write(f"""<?xml version="1.0"?>
<!-- generated by generate.py in this folder; do not edit -->
<DCAPP>
    <Variable Type="#_variable_integer_" InitialValue="0">FRAME</Variable>
{variables}    <Variable Type="#_variable_double_" InitialValue="0">ANGLE</Variable>
    <Variable Type="#_variable_integer_" InitialValue="0">BLINK_TRIGGER</Variable>
    <Logic File="logic/logic.so"/>
    <Window Title="bench: 07-full-mix" X="0" Y="0" Width="{W}" Height="{H}">
        <Panel VirtualWidth="{W}" VirtualHeight="{H}" BackgroundColor="0 0 0 1">
            <Set Variable="FRAME" Operator="#_set_add_">1</Set>
{body}        </Panel>
    </Window>
</DCAPP>
""")


if __name__ == "__main__":
    main()
