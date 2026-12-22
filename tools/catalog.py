#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
# Generates src/catalog.inc and docs/CAMERAS.md from the camera list below.
# Type: IMG = periodically refreshed still image (no VLC needed), HLS = live video stream (VLC)
import os

FW = "https://www.foto-webcam.eu/webcam/%s/current/1920.jpg"
FWI = "https://www.foto-webcam.eu/webcam/%s/"
DT = "https://weathercam.digitraffic.fi/%s.jpg"

# (id, name, region, theme, type, url, interval_s, default_on, operator, info_url)
C = []
def add(*a): C.append(a)

# --- Siegerland & Sauerland -------------------------------------------------
R="R_LOCAL"
add("hilchenbach-markt","Hilchenbach – Marktplatz",R,"T_TOWN","IMG","https://service.hilchenbach.de/Marktplatz.jpg",120,1,"Stadt Hilchenbach","https://www.hilchenbach.de/")
add("hilchenbach-ruinenerweg","Hilchenbach – Ruinener Weg",R,"T_TOWN","IMG","https://service.hilchenbach.de/RuinenerWeg.jpg",120,1,"Stadt Hilchenbach","https://www.hilchenbach.de/")
add("hesselbach-lift","Bad Laasphe – Hesselbacher Gletscher, Lift Mitte",R,"T_MOUNT","IMG","https://webcam.freibad-hesselbach.de/gletscher/Lift-Mitte.jpg",300,0,"Skilift Hesselbacher Gletscher","https://www.hesselbachergletscher.de/oeffnungszeitenpreise/webcams/")
add("hesselbach-tal","Bad Laasphe – Hesselbacher Gletscher, Talstation",R,"T_MOUNT","IMG","https://webcam.freibad-hesselbach.de/gletscher/talstation.jpg",300,0,"Skilift Hesselbacher Gletscher","https://www.hesselbachergletscher.de/oeffnungszeitenpreise/webcams/")
add("hesselbach-huette","Bad Laasphe – Hesselbacher Gletscher, Skihütte",R,"T_MOUNT","IMG","https://webcam.freibad-hesselbach.de/gletscher/skihuette.jpg",300,0,"Skilift Hesselbacher Gletscher","https://www.hesselbachergletscher.de/oeffnungszeitenpreise/webcams/")
add("kahler-asten","Winterberg – Kahler Asten",R,"T_MOUNT","IMG","https://sauerland.camera/webcam/kahler-asten-sw/current/1920.jpg",600,1,"sauerland.camera","https://sauerland.camera/")
add("winterberg-bobhaus","Winterberg – Bobbahn",R,"T_MOUNT","IMG","https://sauerland.camera/webcam/winterberg-bobhaus/current/1920.jpg",600,0,"sauerland.camera","https://sauerland.camera/")
add("postwiese-1","Winterberg-Neuastenberg – Postwiese 1",R,"T_MOUNT","IMG","https://webcams.postwiese.de/webcam1/cam.jpg",300,0,"Postwiese Neuastenberg","https://www.postwiese.de/")
add("postwiese-3","Winterberg-Neuastenberg – Postwiese 3",R,"T_MOUNT","IMG","https://webcams.postwiese.de/webcam3/cam.jpg",300,0,"Postwiese Neuastenberg","https://www.postwiese.de/")
add("braunshausen","Hallenberg-Braunshausen – Wetterwebcam",R,"T_TOWN","IMG","https://wetterstationen.wetter-sauerland.de/webcambraunshausen/cam_current.jpg",600,0,"wetter-sauerland.de","https://www.wetter-sauerland.de/")
add("hallenberg-bollerberg","Hallenberg – Bollerberg",R,"T_TOWN","IMG","https://www.hallenberg.digital/webcam/bollerberg/aktuell/bollerberg.jpg",300,0,"Stadt Hallenberg","https://www.hallenberg.digital/")
add("ettelsberg","Willingen – Ettelsberg (Hochheideturm)",R,"T_MOUNT","IMG",FW%"ettelsberg",600,1,"foto-webcam.eu",FWI%"ettelsberg")

# --- Deutschland ------------------------------------------------------------
R="R_DE"
for i,n,t,d in [
 ("feldberg-ts","Großer Feldberg (Taunus) – Blick auf Frankfurt","T_TOWN",1),
 ("wetteronline-bonn","Bonn – Friedrich-Ebert-Brücke","T_TOWN",0),
 ("luisenplatz","Darmstadt – Luisenplatz","T_TOWN",0),
 ("tum-olympiapark","München – Olympiapark","T_TOWN",0),
 ("norderney","Norderney – Nordsee","T_SEA",1),
 ("flensburg","Flensburg – Förde","T_SEA",0),
 ("husum-hafenklappbruecke","Husum – Hafen","T_SEA",0),
 ("zugspitze","Zugspitze – Gipfel","T_MOUNT",1),
 ("eibsee-hotel","Grainau – Eibsee mit Zugspitze","T_MOUNT",0),
 ("wendelstein-west","Wendelstein","T_MOUNT",0),
 ("kampenwand","Kampenwand – Blick über den Chiemsee","T_SEA",0),
 ("herzogstand","Herzogstand – Walchensee","T_SEA",0),
 ("tegelberg","Tegelberg – Füssen und Forggensee","T_MOUNT",0),
 ("nebelhorn","Oberstdorf – Nebelhorn","T_MOUNT",0),
 ("jenner-sued","Berchtesgaden – Jenner","T_MOUNT",0),
 ("windbeutelbaron","Obersalzberg – Blick zum Watzmann","T_MOUNT",0),
 ("berghaus-sonnenfels","Bayerischer Wald – Großer Arber","T_MOUNT",0),
 ("hochblauen","Schwarzwald – Hochblauen","T_MOUNT",0),
]:
    add("fw-"+i,n,R,t,"IMG",FW%i,600,d,"foto-webcam.eu",FWI%i)
add("binz-ostsee","Ostseebad Binz (Live-Video)",R,"T_SEA","HLS","https://cam01.binz-kabel.de/cam1.m3u8",0,1,"Binz-Kabel","https://www.binz-kabel.de/")

# --- Alpen ------------------------------------------------------------------
R="R_ALPS"
for i,n,t,d in [
 ("freiwandeck","Großglockner – Kaiser-Franz-Josefs-Höhe (AT)","T_MOUNT",0),
 ("innsbruck","Innsbruck – Seegrube (AT)","T_TOWN",0),
 ("salzburg","Salzburg – vom Hochstaufen (AT)","T_TOWN",0),
 ("helmut-list-halle","Graz (AT)","T_TOWN",0),
 ("zielhaus-hahnenkamm","Kitzbühel – Hahnenkamm (AT)","T_MOUNT",0),
 ("sonnblick","Sonnblick-Observatorium (AT)","T_MOUNT",0),
 ("gjaidstein","Dachstein – Hallstätter Gletscher (AT)","T_MOUNT",0),
 ("zellamsee","Zell am See – Kitzsteinhorn (AT)","T_SEA",0),
 ("mooserboden","Kaprun – Stausee Mooserboden (AT)","T_SEA",0),
 ("schlegeis","Zillertal – Schlegeis-Stausee (AT)","T_SEA",0),
 ("hochkoenig","Hochkönig – Matrashaus (AT)","T_MOUNT",0),
 ("st-anton","St. Anton am Arlberg (AT)","T_MOUNT",0),
 ("traunstein","Traunstein – Gmundner Hütte (AT)","T_SEA",0),
 ("tisenjoch","Tisenjoch – Ötzi-Fundstelle (AT/IT)","T_MOUNT",0),
 ("dreizinnenblick","Toblach – Drei Zinnen (IT)","T_MOUNT",1),
 ("zallinger","Seiser Alm – Schlern (IT)","T_MOUNT",0),
 ("rittnerhorn","Rittner Horn – Sellagruppe (IT)","T_MOUNT",0),
 ("kronplatz","Kronplatz – Pustertal (IT)","T_MOUNT",0),
 ("chavalatsch","Piz Chavalatsch – Ortler (IT)","T_MOUNT",0),
 ("meran","Meran (IT)","T_TOWN",0),
 ("malcesine","Gardasee – Malcesine (IT)","T_SEA",1),
 ("bardolino","Gardasee – Bardolino (IT)","T_SEA",0),
 ("konkordiahuette","Aletschgletscher – Konkordiahütte (CH)","T_MOUNT",1),
 ("brunnen","Brunnen – Vierwaldstättersee (CH)","T_SEA",0),
 ("hoherkasten","Hoher Kasten – Rheintal (CH)","T_MOUNT",0),
 ("pizol","Pizol – Bad Ragaz (CH)","T_MOUNT",0),
]:
    add("fw-"+i,n,R,t,"IMG",FW%i,600,d,"foto-webcam.eu",FWI%i)

# --- Nordeuropa (Finnland, Digitraffic, CC BY 4.0) -------------------------
R="R_NORTH"
for i,n,t,d in [
 ("C1453501","Kilpisjärvi – Lappland (FI)","T_MOUNT",1),
 ("C1456801","Rovaniemi – Polarkreis / Santa Claus Village (FI)","T_ROAD",0),
 ("C1450401","Saariselkä – Lappland (FI)","T_ROAD",0),
 ("C1453301","Nuorgam – nördlichster Ort der EU (FI)","T_ROAD",0),
 ("C1454401","Ylläs – Landschaftsstraße (FI)","T_NATURE",0),
 ("C1453601","Luosto – Lappland (FI)","T_NATURE",0),
 ("C0351801","Savonlinna – Kyrönsalmi-Brücke (FI)","T_SEA",0),
 ("C0356101","Punkaharju – Seenplatte (FI)","T_SEA",0),
]:
    add("dt-"+i.lower(),n,R,t,"IMG",DT%i,600,d,"Fintraffic / Digitraffic (CC BY 4.0)","https://www.digitraffic.fi/en/road-traffic/")
add("ondrejov-allsky","Ondřejov – Allsky-Kamera Sternwarte (CZ)",R,"T_SPACE","IMG","https://allsky-dk154.asu.cas.cz/AllSkyCurrentImage.JPG",120,0,"Astronomický ústav AV ČR","https://allsky-dk154.asu.cas.cz/")

# --- Nordamerika ------------------------------------------------------------
R="R_NAM"
NPS="National Park Service (public domain)"
add("grca-1","Grand Canyon – South Rim (USA)",R,"T_NATURE","IMG","https://cdn.pixelcaster.com/public.pixelcaster.com/snapshots/grandcanyon-1/latest.jpg",300,1,NPS,"https://www.nps.gov/grca/learn/photosmultimedia/webcams.htm")
add("grca-2","Grand Canyon – Yavapai Point (USA)",R,"T_NATURE","IMG","https://cdn.pixelcaster.com/public.pixelcaster.com/snapshots/grandcanyon-2/latest.jpg",300,0,NPS,"https://www.nps.gov/grca/learn/photosmultimedia/webcams.htm")
add("grca-3","Grand Canyon – Air Quality Cam (USA)",R,"T_NATURE","IMG","https://www.nps.gov/webcams-grca/camera.jpg",900,0,NPS,"https://www.nps.gov/grca/learn/photosmultimedia/webcams.htm")
add("yose-falls","Yosemite – Yosemite Falls (USA)",R,"T_NATURE","IMG","https://cdn.pixelcaster.com/public.pixelcaster.com/snapshots/yosemite-yosfalls/latest.jpg",300,0,NPS,"https://www.nps.gov/yose/learn/photosmultimedia/webcams.htm")
add("mora-mountain","Mount Rainier – Paradise (USA)",R,"T_MOUNT","IMG","https://www.nps.gov/webcams-mora/mountain.jpg",300,1,NPS,"https://www.nps.gov/mora/learn/photosmultimedia/webcams.htm")
add("mora-tatoosh","Mount Rainier – Tatoosh Range (USA)",R,"T_MOUNT","IMG","https://www.nps.gov/webcams-mora/tatoosh.jpg",300,0,NPS,"https://www.nps.gov/mora/learn/photosmultimedia/webcams.htm")
add("yell-washburn","Yellowstone – Mount Washburn (USA)",R,"T_NATURE","IMG","https://www.nps.gov/webcams-yell/washburn_sw.jpg",300,0,NPS,"https://www.nps.gov/yell/learn/photosmultimedia/webcams.htm")
add("yell-mammoth","Yellowstone – Mammoth Hot Springs (USA)",R,"T_NATURE","IMG","https://www.nps.gov/webcams-yell/mammoth_parade.jpg",300,0,NPS,"https://www.nps.gov/yell/learn/photosmultimedia/webcams.htm")
add("glac-mcdonald","Glacier NP – Lake McDonald (USA)",R,"T_SEA","IMG","https://www.nps.gov/webcams-glac/LakeMcDonald1.jpg",300,0,NPS,"https://www.nps.gov/glac/learn/photosmultimedia/webcams.htm")
add("romo-longs","Rocky Mountain NP – Longs Peak (USA)",R,"T_MOUNT","IMG","https://www.nps.gov/webcams-romo/longs_peak.jpg",300,0,NPS,"https://www.nps.gov/romo/learn/photosmultimedia/webcams.htm")
add("acad-jordan","Acadia NP – Jordan Pond (USA)",R,"T_SEA","IMG","https://barharborcam.com/webcams/jordanpond/jordanpond.jpg",300,0,"barharborcam.com","https://www.nps.gov/acad/learn/photosmultimedia/webcams.htm")
DBC="DriveBC – BC Ministry of Transportation"
add("dbc-rogers","Rogers Pass – Glacier NP (CA)",R,"T_ROAD","IMG","https://www.drivebc.ca/images/101.jpg",300,0,DBC,"https://www.drivebc.ca/")
add("dbc-kicking","Kicking Horse Canyon (CA)",R,"T_ROAD","IMG","https://www.drivebc.ca/images/214.jpg",300,0,DBC,"https://www.drivebc.ca/")
add("dbc-lakelouise","Lake Louise (CA)",R,"T_ROAD","IMG","https://www.drivebc.ca/images/219.jpg",300,0,DBC,"https://www.drivebc.ca/")
add("dbc-whistler","Whistler – Village Gate (CA)",R,"T_ROAD","IMG","https://www.drivebc.ca/images/519.jpg",300,0,DBC,"https://www.drivebc.ca/")
add("dbc-lionsgate","Vancouver – Lions Gate Bridge (CA)",R,"T_ROAD","IMG","https://www.drivebc.ca/images/18.jpg",300,0,DBC,"https://www.drivebc.ca/")

# --- Vulkane (USGS, public domain) -----------------------------------------
R="R_VOLC"
USGS="USGS Volcano Hazards Program (public domain)"
add("hvo-v1","Kīlauea – Halemaʻumaʻu West, V1cam (Hawaii)",R,"T_VOLC","IMG","https://volcanoes.usgs.gov/observatories/hvo/cams/V1cam/images/M.jpg",300,1,USGS,"https://www.usgs.gov/volcanoes/kilauea/summit-webcams")
add("hvo-v3","Kīlauea – Halemaʻumaʻu Süd, V3cam (Hawaii)",R,"T_VOLC","IMG","https://volcanoes.usgs.gov/cams/V3cam/images/M.jpg",300,0,USGS,"https://www.usgs.gov/volcanoes/kilauea/summit-webcams")
add("hvo-f1","Kīlauea – Wärmebild F1cam (Hawaii)",R,"T_VOLC","IMG","https://volcanoes.usgs.gov/observatories/hvo/cams/F1cam/images/M.jpg",300,0,USGS,"https://www.usgs.gov/volcanoes/kilauea/summit-webcams")
add("hvo-mk2","Mauna Loa – vom Mauna Kea, MK2cam (Hawaii)",R,"T_VOLC","IMG","https://volcanoes.usgs.gov/cams/MK2cam/images/M.jpg",300,0,USGS,"https://www.usgs.gov/observatories/hvo/multimedia/webcams")
add("sthelens","Mount St. Helens – Johnston Ridge (USA)",R,"T_VOLC","IMG","https://volcanoes.usgs.gov/vsc/captures/st_helens/jro-webcam.jpg",300,0,USGS,"https://www.usgs.gov/programs/VHP/multimedia/webcams")
add("yellowstone-lake","Yellowstone Lake (USA)",R,"T_VOLC","IMG","https://volcanoes.usgs.gov/vsc/captures/yellowstone/current_ylake.jpg",300,0,USGS,"https://www.usgs.gov/programs/VHP/multimedia/webcams")

# --- Asien / Südamerika / Antarktis ---------------------------------------
add("hko-vpb","Hongkong – Victoria Peak (HKO)","R_ASIA","T_TOWN","IMG","https://www.hko.gov.hk/wxinfo/aws/hko_mica/vpb/latest_VPB.jpg",300,0,"Hong Kong Observatory","https://www.hko.gov.hk/en/wxinfo/ts/webcam/")
add("hko-cp1","Hongkong – Central Pier (HKO)","R_ASIA","T_TOWN","IMG","https://www.hko.gov.hk/wxinfo/aws/hko_mica/cp1/latest_CP1.jpg",300,0,"Hong Kong Observatory","https://www.hko.gov.hk/en/wxinfo/ts/webcam/")
add("hko-ic1","Hongkong – International Commerce Centre (HKO)","R_ASIA","T_TOWN","IMG","https://www.hko.gov.hk/wxinfo/aws/hko_mica/ic1/latest_IC1.jpg",300,0,"Hong Kong Observatory","https://www.hko.gov.hk/en/wxinfo/ts/webcam/")
add("eso-paranal","ESO Paranal-Observatorium – Panorama (Chile)","R_SAM","T_SPACE","IMG","https://www.eso.org/public/archives/static/pano/latest/POI/preset_1.jpg",900,0,"ESO (CC BY 4.0)","https://www.eso.org/public/outreach/webcams/")
AAD="Australian Antarctic Division"
add("aad-casey","Casey-Station (Antarktis)","R_ANT","T_POLAR","IMG","https://images.antarctica.gov.au/webcams/casey/latest.jpg",600,1,AAD,"https://www.antarctica.gov.au/antarctic-operations/webcams/")
add("aad-davis","Davis-Station (Antarktis)","R_ANT","T_POLAR","IMG","https://images.antarctica.gov.au/webcams/davis/latest.jpg",600,0,AAD,"https://www.antarctica.gov.au/antarctic-operations/webcams/")
add("aad-mawson","Mawson-Station (Antarktis)","R_ANT","T_POLAR","IMG","https://images.antarctica.gov.au/webcams/mawson/latest.jpg",600,0,AAD,"https://www.antarctica.gov.au/antarctic-operations/webcams/")

# --- Weltraum & Erde --------------------------------------------------------
R="R_SPACE"
SDO="NASA SDO (public domain)"
add("sdo-193","Sonne – SDO AIA 193 Å (Korona)",R,"T_SPACE","IMG","https://sdo.gsfc.nasa.gov/assets/img/latest/latest_1024_0193.jpg",900,1,SDO,"https://sdo.gsfc.nasa.gov/data/")
add("sdo-171","Sonne – SDO AIA 171 Å",R,"T_SPACE","IMG","https://sdo.gsfc.nasa.gov/assets/img/latest/latest_1024_0171.jpg",900,0,SDO,"https://sdo.gsfc.nasa.gov/data/")
add("sdo-304","Sonne – SDO AIA 304 Å (Chromosphäre)",R,"T_SPACE","IMG","https://sdo.gsfc.nasa.gov/assets/img/latest/latest_1024_0304.jpg",900,0,SDO,"https://sdo.gsfc.nasa.gov/data/")
add("sdo-hmi","Sonne – SDO HMI (sichtbares Licht)",R,"T_SPACE","IMG","https://sdo.gsfc.nasa.gov/assets/img/latest/latest_1024_HMIIC.jpg",900,0,SDO,"https://sdo.gsfc.nasa.gov/data/")
add("sdo-comp","Sonne – SDO Komposit 211/193/171 Å",R,"T_SPACE","IMG","https://sdo.gsfc.nasa.gov/assets/img/latest/latest_1024_211193171.jpg",900,0,SDO,"https://sdo.gsfc.nasa.gov/data/")
SOHO="ESA/NASA SOHO"
add("soho-c3","Sonnenumgebung – SOHO LASCO C3",R,"T_SPACE","IMG","https://soho.nascom.nasa.gov/data/realtime/c3/1024/latest.jpg",1800,0,SOHO,"https://soho.nascom.nasa.gov/data/realtime-images.html")
add("soho-c2","Sonnenkorona – SOHO LASCO C2",R,"T_SPACE","IMG","https://soho.nascom.nasa.gov/data/realtime/c2/1024/latest.jpg",1800,0,SOHO,"https://soho.nascom.nasa.gov/data/realtime-images.html")
add("soho-eit304","Sonne – SOHO EIT 304 Å",R,"T_SPACE","IMG","https://soho.nascom.nasa.gov/data/realtime/eit_304/1024/latest.jpg",1800,0,SOHO,"https://soho.nascom.nasa.gov/data/realtime-images.html")
GOES="NOAA NESDIS STAR (public domain)"
add("goes-east","Erde – GOES-East (Amerika/Atlantik)",R,"T_SPACE","IMG","https://cdn.star.nesdis.noaa.gov/GOES19/ABI/FD/GEOCOLOR/1808x1808.jpg",600,1,GOES,"https://www.star.nesdis.noaa.gov/GOES/")
add("goes-west","Erde – GOES-West (Pazifik)",R,"T_SPACE","IMG","https://cdn.star.nesdis.noaa.gov/GOES18/ABI/FD/GEOCOLOR/1808x1808.jpg",600,0,GOES,"https://www.star.nesdis.noaa.gov/GOES/")
SWPC="NOAA SWPC (public domain)"
add("aurora-north","Polarlicht-Vorhersage Nordhalbkugel (NOAA)",R,"T_SPACE","IMG","https://services.swpc.noaa.gov/images/animations/ovation/north/latest.jpg",600,0,SWPC,"https://www.swpc.noaa.gov/products/aurora-30-minute-forecast")
add("aurora-south","Polarlicht-Vorhersage Südhalbkugel (NOAA)",R,"T_SPACE","IMG","https://services.swpc.noaa.gov/images/animations/ovation/south/latest.jpg",600,0,SWPC,"https://www.swpc.noaa.gov/products/aurora-30-minute-forecast")

REG_ORDER=["R_LOCAL","R_DE","R_ALPS","R_NORTH","R_NAM","R_VOLC","R_SAM","R_ASIA","R_ANT","R_SPACE"]
REG_DE={"R_LOCAL":"Siegerland & Sauerland","R_DE":"Deutschland","R_ALPS":"Alpen (AT/IT/CH)","R_NORTH":"Nord- und Mitteleuropa","R_NAM":"Nordamerika","R_VOLC":"Vulkane","R_SAM":"Südamerika","R_ASIA":"Asien","R_ANT":"Antarktis","R_SPACE":"Weltraum & Erde"}
TH_DE={"T_TOWN":"Stadt & Ort","T_MOUNT":"Berge","T_SEA":"Meer & Seen","T_NATURE":"Natur & Parks","T_VOLC":"Vulkane","T_ROAD":"Straßen","T_SPACE":"Weltraum & Wetter","T_POLAR":"Polarregionen"}

def cstr(s): return 'L"' + s.replace('\\','\\\\').replace('"','\\"') + '"'

root=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ids=set()
with open(os.path.join(root,"src","catalog.inc"),"w",encoding="utf-8") as f:
    f.write("// Generated by tools/catalog.py - do not edit by hand.\n// SPDX-License-Identifier: GPL-3.0-or-later\n// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus\n")
    for (i,n,r,t,ty,u,iv,d,op,info) in sorted(C,key=lambda x:REG_ORDER.index(x[2])):
        assert i not in ids, i; ids.add(i)
        st = "SourceType::Image" if ty=="IMG" else "SourceType::Stream"
        f.write("{ %s, %s, %s, %s, %s, %s, %d, %s, %s, %s },\n" % (cstr(i),cstr(n),r,t,st,cstr(u),iv,"true" if d else "false",cstr(op),cstr(info)))
with open(os.path.join(root,"docs","CAMERAS.md"),"w",encoding="utf-8") as f:
    f.write("# Built-in camera list\n\n")
    f.write("All entries were checked on 2026-12-21 (HTTP 200, current image). Public webcams change or disappear without notice; ")
    f.write("the screen saver skips sources that fail and retries them later.\n\n")
    f.write("The images belong to their operators. The list is provided as examples for **private use**. ")
    f.write("Please respect the operators' terms of use. *Type*: `Image` = still image refreshed periodically (works without VLC), ")
    f.write("`Stream` = live video (requires VLC). Entries marked ✔ are enabled by default.\n\n")
    f.write("Total: %d sources\n\n" % len(C))
    for r in REG_ORDER:
        rows=[c for c in C if c[2]==r]
        if not rows: continue
        f.write("## %s\n\n| | Name | Theme | Type | Refresh | Operator | URL |\n|---|---|---|---|---|---|---|\n" % REG_DE[r])
        for (i,n,rr,t,ty,u,iv,d,op,info) in rows:
            f.write("| %s | [%s](%s) | %s | %s | %s | %s | `%s` |\n" % ("✔" if d else "", n, info, TH_DE[t], "Image" if ty=="IMG" else "Stream", ("%d s"%iv) if iv else "live", op, u))
        f.write("\n")
    f.write("## Not included\n\nMany tourism webcams (e.g. feratel, panomax, livespotting, earthcam, skylinewebcams) use player pages with ")
    f.write("short-lived, tokenised stream URLs. They cannot be added as a stable URL and are therefore not part of this list. ")
    f.write("YouTube streams are not supported.\n")
print(len(C),"sources")
