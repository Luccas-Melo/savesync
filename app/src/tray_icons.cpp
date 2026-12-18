#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <memory>
#include <string>
#pragma comment(lib,"gdiplus.lib")
using namespace Gdiplus;
struct DrawingRuntime { ULONG_PTR token=0; DrawingRuntime(){GdiplusStartupInput input;GdiplusStartup(&token,&input,nullptr);}~DrawingRuntime(){if(token)GdiplusShutdown(token);} };
static void rounded(GraphicsPath& p,float x,float y,float w,float h,float r){p.AddArc(x,y,r*2,r*2,180,90);p.AddArc(x+w-r*2,y,r*2,r*2,270,90);p.AddArc(x+w-r*2,y+h-r*2,r*2,r*2,0,90);p.AddArc(x,y+h-r*2,r*2,r*2,90,90);p.CloseFigure();}
extern "C" void tray_draw_icon(HDC dc,UINT id,const RECT* r,COLORREF color){static DrawingRuntime runtime;Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.TranslateTransform((float)r->left,(float)r->top);g.ScaleTransform((r->right-r->left)/24.f,(r->bottom-r->top)/24.f);Pen pen(Color(255,GetRValue(color),GetGValue(color),GetBValue(color)),1.9f);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);pen.SetLineJoin(LineJoinRound);GraphicsPath p;
if(id==1006){rounded(p,2.5f,4,19,12,2);p.StartFigure();p.AddLine(9,20,15,20);p.StartFigure();p.AddLine(12,16,12,20);}
else if(id==1001){g.DrawArc(&pen,4.f,4.f,16.f,16.f,-7.f,-311.f);PointF arrow[]={{20,5},{20,11},{14,11}};g.DrawLines(&pen,arrow,3);}
else if(id==1004){rounded(p,3,4,7,16,1.5f);rounded(p,12,4,7,10,1.5f);p.StartFigure();p.AddLine(12,18,19,18);}
else if(id==1002){PointF points[]={{3,7},{4,6},{9,6},{11,8},{19,8},{20,9},{20,18},{19,19},{4,19},{3,18},{3,7}};p.AddLines(points,11);}
else if(id==1003){g.DrawArc(&pen,3.f,3.f,18.f,18.f,180.f,-312.f);PointF arrow[]={{3,4},{3,9},{8,9}},hand[]={{12,8},{12,12},{15,14}};g.DrawLines(&pen,arrow,3);g.DrawLines(&pen,hand,3);}
else if(id==1005){p.AddLine(6,6,18,18);p.StartFigure();p.AddLine(18,6,6,18);}g.DrawPath(&pen,&p);}

extern "C" void boot_draw_spinner(HDC dc,int x,int y,int size,float angle){static DrawingRuntime runtime;Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);Pen track(Color(40,85,186,175),1.9f),pen(Color(255,85,186,175),1.9f);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);g.DrawEllipse(&track,(REAL)x,(REAL)y,(REAL)size,(REAL)size);g.DrawArc(&pen,(REAL)x,(REAL)y,(REAL)size,(REAL)size,angle,260.f);}

extern "C" void boot_draw_logo(HDC dc,const wchar_t* file,HICON icon,int x,int y,int size,float angle){static DrawingRuntime runtime;static std::wstring loaded;static std::unique_ptr<Bitmap> image,fallback;if(file&&loaded!=file){loaded=file;image.reset(new Bitmap(file));if(image->GetLastStatus()!=Ok)image.reset();}if(!image&&!fallback&&icon)fallback.reset(new Bitmap(icon));Bitmap* logo=image?image.get():fallback.get();if(!logo)return;Graphics g(dc);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetSmoothingMode(SmoothingModeAntiAlias);g.TranslateTransform(x+size/2.f,y+size/2.f);float scale=(float)cos(angle);if(scale>-.012f&&scale<.012f)scale=scale<0?-.012f:.012f;g.ScaleTransform(scale,1.f);g.DrawImage(logo,RectF(-size/2.f,-size/2.f,(REAL)size,(REAL)size));}
