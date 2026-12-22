#pragma once
// Lucide paths converted from the supplied SVGs to cubic curves in 24-unit coordinates.
// See LUCIDE-LICENSE.txt.
void iconPath(Gdiplus::GraphicsPath &path, int id) {
    switch (id) {
    case 0: // notebook-tabs
        roundedPath(path, 4, 2, 16, 20, 2);
        for (int y : {6, 10, 14, 18}) {
            path.StartFigure();
            path.AddLine(2, y, 6, y);
        }
        path.StartFigure();
        path.AddLine(15, 2, 15, 22);
        for (int y : {7, 12, 17}) {
            path.StartFigure();
            path.AddLine(15, y, 20, y);
        }
        break;
    case 1: // mouse-pointer-2-off
        path.StartFigure();
        path.AddLine(12.1000f, 6.2500f, 4.3800f, 3.0700f);
        path.AddBezier(4.3800f, 3.0700f, 4.0063f, 2.9181f, 3.5779f, 3.0057f, 3.2937f, 3.2920f);
        path.AddBezier(3.2937f, 3.2920f, 3.0095f, 3.5784f, 2.9253f, 4.0074f, 3.0800f, 4.3800f);
        path.AddLine(3.0800f, 4.3800f, 6.2500f, 12.0900f);
        path.StartFigure();
        path.AddLine(22.0000f, 2.0000f, 2.0000f, 22.0000f);
        path.StartFigure();
        path.AddLine(7.9000f, 16.1000f, 10.0700f, 21.3800f);
        path.AddBezier(10.0700f, 21.3800f, 10.2255f, 21.7655f, 10.6032f, 22.0147f, 11.0188f, 22.0058f);
        path.AddBezier(11.0188f, 22.0058f, 11.4344f, 21.9969f, 11.8012f, 21.7318f, 11.9400f, 21.3400f);
        path.AddLine(11.9400f, 21.3400f, 13.9700f, 15.7600f);
        path.AddBezier(13.9700f, 15.7600f, 14.2731f, 14.9226f, 14.9326f, 14.2631f, 15.7700f, 13.9600f);
        path.AddLine(15.7700f, 13.9600f, 21.4800f, 11.8800f);
        path.AddBezier(21.4800f, 11.8800f, 21.8168f, 11.6945f, 22.0174f, 11.3324f, 21.9961f, 10.9485f);
        path.AddBezier(21.9961f, 10.9485f, 21.9748f, 10.5647f, 21.7353f, 10.2270f, 21.3800f, 10.0800f);
        path.AddLine(21.3800f, 10.0800f, 16.1000f, 7.9000f);
        break;
    case 2: // pin
        path.StartFigure();
        path.AddLine(12.0000f, 17.0000f, 12.0000f, 22.0000f);
        path.StartFigure();
        path.AddBezier(9.0000f, 10.7600f, 8.9996f, 11.5189f, 8.5697f, 12.2123f, 7.8900f, 12.5500f);
        path.AddLine(7.8900f, 12.5500f, 6.1100f, 13.4500f);
        path.AddBezier(6.1100f, 13.4500f, 5.4303f, 13.7877f, 5.0004f, 14.4811f, 5.0000f, 15.2400f);
        path.AddLine(5.0000f, 15.2400f, 5.0000f, 16.0000f);
        path.AddBezier(5.0000f, 16.0000f, 5.0000f, 16.5523f, 5.4477f, 17.0000f, 6.0000f, 17.0000f);
        path.AddLine(6.0000f, 17.0000f, 18.0000f, 17.0000f);
        path.AddBezier(18.0000f, 17.0000f, 18.5523f, 17.0000f, 19.0000f, 16.5523f, 19.0000f, 16.0000f);
        path.AddLine(19.0000f, 16.0000f, 19.0000f, 15.2400f);
        path.AddBezier(19.0000f, 15.2400f, 18.9996f, 14.4811f, 18.5697f, 13.7877f, 17.8900f, 13.4500f);
        path.AddLine(17.8900f, 13.4500f, 16.1100f, 12.5500f);
        path.AddBezier(16.1100f, 12.5500f, 15.4303f, 12.2123f, 15.0004f, 11.5189f, 15.0000f, 10.7600f);
        path.AddLine(15.0000f, 10.7600f, 15.0000f, 7.0000f);
        path.AddBezier(15.0000f, 7.0000f, 15.0000f, 6.4477f, 15.4477f, 6.0000f, 16.0000f, 6.0000f);
        path.AddBezier(16.0000f, 6.0000f, 17.1046f, 6.0000f, 18.0000f, 5.1046f, 18.0000f, 4.0000f);
        path.AddBezier(18.0000f, 4.0000f, 18.0000f, 2.8954f, 17.1046f, 2.0000f, 16.0000f, 2.0000f);
        path.AddLine(16.0000f, 2.0000f, 8.0000f, 2.0000f);
        path.AddBezier(8.0000f, 2.0000f, 6.8954f, 2.0000f, 6.0000f, 2.8954f, 6.0000f, 4.0000f);
        path.AddBezier(6.0000f, 4.0000f, 6.0000f, 5.1046f, 6.8954f, 6.0000f, 8.0000f, 6.0000f);
        path.AddBezier(8.0000f, 6.0000f, 8.5523f, 6.0000f, 9.0000f, 6.4477f, 9.0000f, 7.0000f);
        path.AddLine(9.0000f, 7.0000f, 9.0000f, 10.7600f);
        path.CloseFigure();
        break;
    case 3: // settings
        path.StartFigure();
        path.AddBezier(9.6710f, 4.1360f, 9.7852f, 2.9348f, 10.7939f, 2.0174f, 12.0005f, 2.0174f);
        path.AddBezier(12.0005f, 2.0174f, 13.2071f, 2.0174f, 14.2158f, 2.9348f, 14.3300f, 4.1360f);
        path.AddBezier(14.3300f, 4.1360f, 14.3972f, 4.8959f, 14.8307f, 5.5754f, 15.4915f, 5.9567f);
        path.AddBezier(15.4915f, 5.9567f, 16.1523f, 6.3379f, 16.9574f, 6.3731f, 17.6490f, 6.0510f);
        path.AddBezier(17.6490f, 6.0510f, 18.7452f, 5.5533f, 20.0402f, 5.9686f, 20.6425f, 7.0111f);
        path.AddBezier(20.6425f, 7.0111f, 21.2448f, 8.0536f, 20.9577f, 9.3829f, 19.9790f, 10.0840f);
        path.AddBezier(19.9790f, 10.0840f, 19.3547f, 10.5220f, 18.9830f, 11.2369f, 18.9830f, 11.9995f);
        path.AddBezier(18.9830f, 11.9995f, 18.9830f, 12.7621f, 19.3547f, 13.4770f, 19.9790f, 13.9150f);
        path.AddBezier(19.9790f, 13.9150f, 20.9577f, 14.6161f, 21.2448f, 15.9454f, 20.6425f, 16.9879f);
        path.AddBezier(20.6425f, 16.9879f, 20.0402f, 18.0304f, 18.7452f, 18.4457f, 17.6490f, 17.9480f);
        path.AddBezier(17.6490f, 17.9480f, 16.9574f, 17.6259f, 16.1523f, 17.6611f, 15.4915f, 18.0423f);
        path.AddBezier(15.4915f, 18.0423f, 14.8307f, 18.4236f, 14.3972f, 19.1031f, 14.3300f, 19.8630f);
        path.AddBezier(14.3300f, 19.8630f, 14.2158f, 21.0642f, 13.2071f, 21.9816f, 12.0005f, 21.9816f);
        path.AddBezier(12.0005f, 21.9816f, 10.7939f, 21.9816f, 9.7852f, 21.0642f, 9.6710f, 19.8630f);
        path.AddBezier(9.6710f, 19.8630f, 9.6039f, 19.1028f, 9.1703f, 18.4230f, 8.5092f, 18.0417f);
        path.AddBezier(8.5092f, 18.0417f, 7.8481f, 17.6604f, 7.0427f, 17.6254f, 6.3510f, 17.9480f);
        path.AddBezier(6.3510f, 17.9480f, 5.2548f, 18.4457f, 3.9598f, 18.0304f, 3.3575f, 16.9879f);
        path.AddBezier(3.3575f, 16.9879f, 2.7552f, 15.9454f, 3.0423f, 14.6161f, 4.0210f, 13.9150f);
        path.AddBezier(4.0210f, 13.9150f, 4.6453f, 13.4770f, 5.0170f, 12.7621f, 5.0170f, 11.9995f);
        path.AddBezier(5.0170f, 11.9995f, 5.0170f, 11.2369f, 4.6453f, 10.5220f, 4.0210f, 10.0840f);
        path.AddBezier(4.0210f, 10.0840f, 3.0437f, 9.3826f, 2.7574f, 8.0544f, 3.3590f, 7.0127f);
        path.AddBezier(3.3590f, 7.0127f, 3.9606f, 5.9710f, 5.2540f, 5.5551f, 6.3500f, 6.0510f);
        path.AddBezier(6.3500f, 6.0510f, 7.0416f, 6.3731f, 7.8467f, 6.3379f, 8.5075f, 5.9567f);
        path.AddBezier(8.5075f, 5.9567f, 9.1683f, 5.5754f, 9.6018f, 4.8959f, 9.6690f, 4.1360f);
        path.AddEllipse(9, 9, 6, 6);
        break;
    case 4: // minus
        path.StartFigure();
        path.AddLine(4.0f, 12.0f, 20.0f, 12.0f);
        break;
    case 5: // square
        roundedPath(path, 3, 3, 18, 18, 2);
        break;
    case 6: // x
        path.StartFigure();
        path.AddLine(18.0000f, 6.0000f, 6.0000f, 18.0000f);
        path.StartFigure();
        path.AddLine(6.0000f, 6.0000f, 18.0000f, 18.0000f);
        break;
    case 7: // snowflake
        path.StartFigure();
        path.AddLine(10.0000f, 20.0000f, 8.7500f, 17.5000f);
        path.AddLine(8.7500f, 17.5000f, 6.0000f, 18.0000f);
        path.StartFigure();
        path.AddLine(10.0000f, 4.0000f, 8.7500f, 6.5000f);
        path.AddLine(8.7500f, 6.5000f, 6.0000f, 6.0000f);
        path.StartFigure();
        path.AddLine(14.0000f, 20.0000f, 15.2500f, 17.5000f);
        path.AddLine(15.2500f, 17.5000f, 18.0000f, 18.0000f);
        path.StartFigure();
        path.AddLine(14.0000f, 4.0000f, 15.2500f, 6.5000f);
        path.AddLine(15.2500f, 6.5000f, 18.0000f, 6.0000f);
        path.StartFigure();
        path.AddLine(17.0000f, 21.0000f, 14.0000f, 15.0000f);
        path.AddLine(14.0000f, 15.0000f, 10.0000f, 15.0000f);
        path.StartFigure();
        path.AddLine(17.0000f, 3.0000f, 14.0000f, 9.0000f);
        path.AddLine(14.0000f, 9.0000f, 15.5000f, 12.0000f);
        path.StartFigure();
        path.AddLine(2.0000f, 12.0000f, 8.5000f, 12.0000f);
        path.AddLine(8.5000f, 12.0000f, 10.0000f, 9.0000f);
        path.StartFigure();
        path.AddLine(20.0000f, 10.0000f, 18.5000f, 12.0000f);
        path.AddLine(18.5000f, 12.0000f, 20.0000f, 14.0000f);
        path.StartFigure();
        path.AddLine(22.0000f, 12.0000f, 15.5000f, 12.0000f);
        path.AddLine(15.5000f, 12.0000f, 14.0000f, 15.0000f);
        path.StartFigure();
        path.AddLine(4.0000f, 10.0000f, 5.5000f, 12.0000f);
        path.AddLine(5.5000f, 12.0000f, 4.0000f, 14.0000f);
        path.StartFigure();
        path.AddLine(7.0000f, 21.0000f, 10.0000f, 15.0000f);
        path.AddLine(10.0000f, 15.0000f, 8.5000f, 12.0000f);
        path.StartFigure();
        path.AddLine(7.0000f, 3.0000f, 10.0000f, 9.0000f);
        path.AddLine(10.0000f, 9.0000f, 14.0000f, 9.0000f);
        break;
    case 8: // notebook-pen
        path.StartFigure();
        path.AddLine(13.4000f, 2.0000f, 6.0000f, 2.0000f);
        path.AddBezier(6.0000f, 2.0000f, 4.8954f, 2.0000f, 4.0000f, 2.8954f, 4.0000f, 4.0000f);
        path.AddLine(4.0000f, 4.0000f, 4.0000f, 20.0000f);
        path.AddBezier(4.0000f, 20.0000f, 4.0000f, 21.1046f, 4.8954f, 22.0000f, 6.0000f, 22.0000f);
        path.AddLine(6.0000f, 22.0000f, 18.0000f, 22.0000f);
        path.AddBezier(18.0000f, 22.0000f, 19.1046f, 22.0000f, 20.0000f, 21.1046f, 20.0000f, 20.0000f);
        path.AddLine(20.0000f, 20.0000f, 20.0000f, 12.6000f);
        path.StartFigure();
        path.AddLine(2.0000f, 6.0000f, 6.0000f, 6.0000f);
        path.StartFigure();
        path.AddLine(2.0000f, 10.0000f, 6.0000f, 10.0000f);
        path.StartFigure();
        path.AddLine(2.0000f, 14.0000f, 6.0000f, 14.0000f);
        path.StartFigure();
        path.AddLine(2.0000f, 18.0000f, 6.0000f, 18.0000f);
        path.StartFigure();
        path.AddBezier(21.3780f, 5.6260f, 22.2075f, 4.7965f, 22.2075f, 3.4515f, 21.3780f, 2.6220f);
        path.AddBezier(21.3780f, 2.6220f, 20.5485f, 1.7925f, 19.2035f, 1.7925f, 18.3740f, 2.6220f);
        path.AddLine(18.3740f, 2.6220f, 13.3640f, 7.6340f);
        path.AddBezier(13.3640f, 7.6340f, 13.1262f, 7.8716f, 12.9522f, 8.1653f, 12.8580f, 8.4880f);
        path.AddLine(12.8580f, 8.4880f, 12.0210f, 11.3580f);
        path.AddBezier(12.0210f, 11.3580f, 11.9699f, 11.5333f, 12.0184f, 11.7225f, 12.1474f, 11.8516f);
        path.AddBezier(12.1474f, 11.8516f, 12.2765f, 11.9806f, 12.4657f, 12.0291f, 12.6410f, 11.9780f);
        path.AddLine(12.6410f, 11.9780f, 15.5110f, 11.1410f);
        path.AddBezier(15.5110f, 11.1410f, 15.8337f, 11.0468f, 16.1274f, 10.8728f, 16.3650f, 10.6350f);
        path.AddLine(16.3650f, 10.6350f, 21.3780f, 5.6260f);
        path.CloseFigure();
        break;
    case 9: // power
        path.StartFigure();
        path.AddLine(12.0000f, 2.0000f, 12.0000f, 12.0000f);
        path.StartFigure();
        path.AddBezier(18.4000f, 6.6000f, 21.9086f, 10.1099f, 21.9138f, 15.7975f, 18.4117f, 19.3138f);
        path.AddBezier(18.4117f, 19.3138f, 14.9096f, 22.8302f, 9.2220f, 22.8480f, 5.6979f, 19.3537f);
        path.AddBezier(5.6979f, 19.3537f, 2.1739f, 15.8593f, 2.1435f, 10.1718f, 5.6300f, 6.6400f);
        break;
    case 11: // sticky-note-plus
        path.AddLine(15, 3, 15, 8);
        path.AddArc(15, 7, 2, 2, 180.f, -90.f);
        path.AddLine(16, 9, 21, 9);
        path.StartFigure();
        path.AddLine(21.f, 12.356f, 21.f, 9.f);
        path.AddBezier(21.f, 9.f, 21.f, 8.36f, 20.75f, 7.75f, 20.294f, 7.294f);
        path.AddLine(20.294f, 7.294f, 16.706f, 3.706f);
        path.AddBezier(16.706f, 3.706f, 16.25f, 3.25f, 15.64f, 3.f, 15.f, 3.f);
        path.AddLine(15, 3, 5, 3);
        path.AddArc(3, 3, 4, 4, 270.f, -90.f);
        path.AddLine(3, 5, 3, 19);
        path.AddArc(3, 17, 4, 4, 180.f, -90.f);
        path.AddLine(5.f, 21.f, 12.355f, 21.f);
        path.StartFigure();
        path.AddLine(18, 15, 18, 21);
        path.StartFigure();
        path.AddLine(15, 18, 21, 18);
        break;
    case 10: // restore
        roundedPath(path, 3, 7, 14, 14, 2);
        path.StartFigure();
        path.AddLine(7, 6, 7, 3);
        path.AddLine(7, 3, 21, 3);
        path.AddLine(21, 3, 21, 17);
        path.AddLine(21, 17, 18, 17);
        break;
    }
}
