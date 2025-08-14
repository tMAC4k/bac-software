import marimo

__generated_with = "0.14.10"
app = marimo.App(width="medium")


@app.cell(hide_code=True)
def _():
    import marimo as mo
    import pandas as pd
    import plotly.graph_objects as go
    from plotly.subplots import make_subplots
    return go, make_subplots, mo, pd


@app.cell(hide_code=True)
def _(pd):
    aprs = pd.read_csv(
        "data-sanitized/habSat-25.1-Flight-Data-Sanitized-APRS.fi.csv",
        parse_dates=["Time ISO 8601 UTC"],
    ).rename(columns={"Time ISO 8601 UTC": "Time UTC"})

    cm5 = pd.read_csv(
        "data-sanitized/habSat-25.1-Flight-Data-Sanitized-CM5.csv",
        parse_dates=["Time ISO 8601 UTC"],
    ).rename(columns={"Time ISO 8601 UTC": "Time UTC"})

    mcu1 = pd.read_csv(
        "data-sanitized/habSat-25.1-Flight-Data-Sanitized-MCU1.csv",
        parse_dates=["Inferred Time ISO 8601 UTC"],
    ).rename(columns={"Inferred Time ISO 8601 UTC": "Time UTC"})

    mcu2 = pd.read_csv(
        "data-sanitized/habSat-25.1-Flight-Data-Sanitized-MCU2.csv",
        parse_dates=["Inferred Time ISO 8601 UTC"],
    ).rename(columns={"Inferred Time ISO 8601 UTC": "Time UTC"})
    return aprs, cm5, mcu1, mcu2


@app.cell
def _(aprs, cm5, mcu1, mcu2):
    {"aprs": aprs, "cm5": cm5, "mcu1": mcu1, "mcu2": mcu2}
    return


@app.cell
def _(aprs, mo):
    mo.ui.data_explorer(aprs)
    return


@app.cell(hide_code=True)
def _(aprs, go, mcu1, mo):
    alt_aprs_mcu1 = go.Figure()

    alt_aprs_mcu1.add_trace(
        go.Scatter(
            x=aprs["Time UTC"],
            y=aprs["Altitude m"],
            mode="markers",
            name="APRS",
            line=dict(color="blue"),
        )
    )

    alt_aprs_mcu1.add_trace(
        go.Scatter(
            x=mcu1["Time UTC"],
            y=mcu1["Altitude m"],
            mode="markers",
            name="MCU1",
            line=dict(color="orange"),
        )
    )

    # Format
    alt_aprs_mcu1.update_layout(
        title="Altitude Over Time – APRS vs MCU1",
        xaxis_title="Time (UTC)",
        yaxis_title="Altitude (m)",
        hovermode="x unified",
    )
    alt_aprs_mcu1.update_xaxes(
        showgrid=True, tickformat="%H:%M", title_standoff=10
    )
    alt_aprs_mcu1.update_yaxes(showgrid=True)

    mo.ui.plotly(alt_aprs_mcu1)
    return


@app.cell(hide_code=True)
def _(aprs, go, mcu1, mo):
    speed_aprs_mcu1 = go.Figure()

    # Vertical speed – red tones
    speed_aprs_mcu1.add_trace(
        go.Scatter(
            x=aprs["Time UTC"],
            y=aprs["Vertical Speed m/s"],
            mode="markers",
            name="APRS Vertical",
            line=dict(color="crimson"),
        )
    )
    speed_aprs_mcu1.add_trace(
        go.Scatter(
            x=mcu1["Time UTC"],
            y=mcu1["Vertical Speed m/s"],
            mode="markers",
            name="MCU1 Vertical",
            line=dict(color="darkred"),
        )
    )

    # Horizontal speed – blue tones
    speed_aprs_mcu1.add_trace(
        go.Scatter(
            x=aprs["Time UTC"],
            y=aprs["Horizontal Speed m/s"],
            mode="markers",
            name="APRS Horizontal",
            line=dict(color="royalblue"),
        )
    )
    speed_aprs_mcu1.add_trace(
        go.Scatter(
            x=mcu1["Time UTC"],
            y=mcu1["Horizontal Speed m/s"],
            mode="markers",
            name="MCU1 Horizontal",
            line=dict(color="navy"),
        )
    )

    # Layout
    speed_aprs_mcu1.update_layout(
        title="Horizontal and Vertical Speed – APRS vs MCU1",
        xaxis_title="Time (UTC)",
        yaxis_title="Speed (m/s)",
        hovermode="x unified",
    )
    speed_aprs_mcu1.update_xaxes(
        showgrid=True, tickformat="%H:%M", title_standoff=10
    )
    speed_aprs_mcu1.update_yaxes(showgrid=True)

    mo.ui.plotly(speed_aprs_mcu1)
    return


@app.cell(hide_code=True)
def _(aprs, cm5, go, make_subplots, mcu2, mo):
    # Create figure with secondary y-axis
    temp_chart = make_subplots(specs=[[{"secondary_y": True}]])

    # APRS temperature
    temp_chart.add_trace(
        go.Scatter(
            x=aprs["Time UTC"],
            y=aprs["Temperature C"],
            mode="lines+markers",
            name="APRS Temp",
            line=dict(color="royalblue"),
        ),
        secondary_y=False,
    )

    # CM5 temperature
    temp_chart.add_trace(
        go.Scatter(
            x=cm5["Time UTC"],
            y=cm5["CPU Temp C"],
            mode="lines+markers",
            name="CM5 CPU Temp",
            line=dict(color="darkorange"),
        ),
        secondary_y=False,
    )

    # MCU2 temperature
    temp_chart.add_trace(
        go.Scatter(
            x=mcu2["Time UTC"],
            y=mcu2["Temperature C"],
            mode="lines+markers",
            name="MCU2 Temp",
            line=dict(color="seagreen"),
        ),
        secondary_y=False,
    )

    # APRS pressure (can be toggled in legend)
    temp_chart.add_trace(
        go.Scatter(
            x=aprs["Time UTC"],
            y=aprs["Ambient Pressure hPa"],
            mode="lines+markers",
            name="APRS Pressure (hPa)",
            line=dict(color="indianred", dash="dot"),
            visible="legendonly",  # hides by default
        ),
        secondary_y=True,
    )

    # Layout
    temp_chart.update_layout(
        title="Temperature and Ambient Pressure Over Time – APRS, CM5, MCU2",
        xaxis_title="Time (UTC)",
        hovermode="x unified",
        legend_title="Data Source",
    )
    temp_chart.update_xaxes(showgrid=True, tickformat="%H:%M", title_standoff=10)
    temp_chart.update_yaxes(
        title_text="Temperature (°C)", secondary_y=False, showgrid=True
    )
    temp_chart.update_yaxes(
        title_text="Pressure (hPa)", secondary_y=True, showgrid=False
    )

    mo.ui.plotly(temp_chart)
    return


if __name__ == "__main__":
    app.run()
