// A few visible edges disagree with collision, including enclosed water
// and elevated platform faces. Trace those stretches in map pixels only.
// Each band covers [top,bottom), with paired [left,right) endpoints on
// its first and last rows. Leave the rest of the generated outline intact.
namespace ManualEdges
{
    static void band(Rows& rows, int top, int bottom, const Edges& first, const Edges& last)
    {
        int n = bottom-top-1;
        for (int y = top; y < bottom; ++y) {
            auto& row = rows.at(y);
            row.clear();
            for (size_t j = 0; j < first.size(); ++j) {
                int step = n ? std::lround((last.at(j)-first[j])*256.0/n) : 0;
                row.push_back(first[j] + ((128+(y-top)*step)>>8));
            }
        }
    }

    static bool traced(int id, Rows& r)
    {
        switch (id) {
            case 12: // TROP01. Leave open water north and south of the log.
                band(r,153,201,{0,765,809,1024},{0,755,825,1024});
                band(r,237,243,{0,1024},{0,1024});
                band(r,243,255,{0,733,790,1024},{0,736,839,1024});
                band(r,255,268,{13,736,840,1024},{163,733,902,1024});
                // The shore clipper handles one water interval per span.
                // Join (0,251) to (163,267), clearing the western pool at y=256.
                for (int y = 252; y < 267; ++y) r[y].front() = ((y-251)*163+8)/16;
                band(r,268,289,{164,733,902,1024},{272,716,982,1024});
                band(r,289,301,{273,716,974,1024},{299,706,1002,1024});
                band(r,301,317,{300,706},{353,679});
                band(r,317,328,{354,678},{493,656});
                band(r,328,341,{494,655},{623,625});
                return true;
            case 13: // TROP02. Around the palms and the open track behind them.
                band(r,77,84,{327,468},{317,546});
                band(r,84,115,{160,187,316,547},{111,219,282,685});
                band(r,257,289,{98,379},{87,382});
                band(r,289,305,{86,383},{80,404});
                band(r,305,329,{80,404,700,703},{72,444,589,712});
                band(r,329,340,{72,444,588,712},{64,450,468,720});
                band(r,340,378,{63,721},{35,768});
                band(r,378,508,{34,768},{0,768});
                return true;
            case 28: // TUNN05. The fence follows a curved cut into the bank.
                band(r,320,355,{0,896},{0,852});
                band(r,355,372,{0,852},{63,833});
                band(r,372,380,{65,833},{128,822});
                band(r,380,396,{139,823},{172,800});
                band(r,396,404,{173,800},{242,786});
                band(r,404,418,{242,786},{237,749});
                band(r,418,438,{237,749},{474,681});
                band(r,438,444,{475,681},{479,674});
                band(r,444,450,{480,559},{534,553});
                band(r,450,458,{},{});
                return true;
            case 37: // GCAN02. Both long edges of the timber span.
                band(r,176,232,{438,500},{568,640});
                band(r,232,256,{570,640},{625,640});
                return true;
            case 38: // GCAN03. Two abutments and the steps between them.
                band(r,313,332,{282,447},{299,426});
                band(r,332,347,{300,424},{307,411});
                band(r,347,406,{304,368},{275,342});
                band(r,406,430,{91,108,275,342},{95,167,251,326});
                band(r,430,434,{95,168,195,326},{96,177,187,327});
                return true;
            case 41: // GCAN06. The return path passes above the ravine.
                band(r,406,454,{144,422,429,768},{186,368,587,768});
                band(r,454,461,{187,368,587,768},{172,360,607,768});
                band(r,461,466,{168,360,608,768},{158,354,626,740});
                band(r,466,470,{156,354,627,695},{139,351,639,653});
                return true;
            case 43:
            case 128: // GCAN08. The pillar base and southern drop are shared.
                band(r,284,321,{79,334,522,729},{96,358,509,739});
                band(r,321,357,{96,359,509,739},{113,390,488,731});
                band(r,357,367,{113,390,488,731},{122,396,475,729});
                return true;
            case 88: // FRZL01. Snow lip between the two timber ramps.
                band(r,388,402,{11,213,292,729},{0,197,362,739});
                band(r,402,414,{0,193,376,740},{0,149,541,768});
                band(r,414,427,{0,145,552,768},{0,101,597,768});
                band(r,427,453,{598,768},{616,768});
                band(r,453,462,{617,768},{732,768});
                return true;
            case 132: // FRZL13. The center rock and the basin below it are not ice.
                band(r,12,15,{},{});
                band(r,15,17,{64,343},{63,344});
                band(r,248,267,{95,640},{90,640});
                band(r,267,275,{90,302,335,640},{87,260,384,640});
                band(r,275,312,{85,252,391,640},{38,239,421,640});
                band(r,312,325,{28,236,429,637},{0,237,432,612});
                band(r,325,351,{0,237,437,609},{0,230,444,583});
                band(r,351,405,{0,229,443,583},{0,217,446,612});
                band(r,405,422,{0,218,447,640},{0,230,458,640});
                band(r,422,460,{0,232,459,640},{0,244,476,640});
                band(r,460,469,{0,233,473,640},{0,223,479,640});
                band(r,469,530,{0,218,477,640},{0,224,498,640});
                band(r,530,575,{0,239,499,640},{0,253,529,640});
                band(r,575,595,{0,59,68,252,539,640},{0,5,74,259,550,640});
                band(r,595,603,{71,266,439,471,547,640},{73,311,440,476,540,640});
                band(r,603,616,{73,312,440,476,540,640},{78,328,388,479,523,640});
                band(r,616,627,{78,344,363,640},{78,360,362,640});
                return true;
            case 135: // FRZL16. Follow the outer edge of the last two floes.
                band(r,565,617,{444,632},{466,604});
                band(r,617,628,{466,604},{473,599});
                band(r,628,652,{473,597},{480,591});
                band(r,652,683,{480,591},{493,587});
                band(r,683,698,{493,586},{559,580});
                band(r,698,709,{},{});
                return true;
            case 152: // FACT01. Follow the raised steel deck across the coolant.
                band(r,127,154,{471,850},{226,875});
                band(r,154,165,{226,876},{230,879});
                band(r,165,182,{230,551,555,879},{237,390,574,875});
                band(r,182,214,{237,388,574,875},{252,411,611,896});
                band(r,214,225,{252,412,612,885},{257,421,626,842});
                band(r,225,265,{258,422,627,842},{276,453,677,896});
                band(r,265,277,{277,454,678,896},{282,463,692,854});
                band(r,277,298,{282,463,692,854},{292,479,716,731});
                band(r,298,320,{292,480},{304,498});
                band(r,320,328,{288,499},{244,505});
                band(r,328,344,{238,505},{236,517});
                band(r,344,372,{224,518},{40,540});
                band(r,372,390,{40,541},{40,550});
                band(r,390,424,{40,550},{40,367});
                band(r,424,435,{40,377},{40,363});
                band(r,435,447,{40,363},{40,358});
                band(r,447,458,{40,357},{40,291});
                band(r,458,485,{40,222},{40,55});
                return true;
            case 170:
            case 171:
            case 172:
            case 174:
            case 175: { // File City. Leave the spillway clear between the two banks.
                int split = id == 170 ? 89 : 87;
                band(r,53,59,{355,535},{351,609});
                band(r,59,split,{350,610,641,719},{326,626,647,732});
                if (id == 170)
                    band(r,89,102,{319,625,675,733},{301,608,724,731});
                else
                    band(r,87,98,{236,626,663,733},{219,610,712,731});
                return true;
            }
            case 226: // MGEN11. The rear walkway returns across a single narrow crosspiece.
                band(r,102,118,{218,1002,1042,1184},{213,776,1055,1197});
                band(r,118,123,{213,775,1056,1198},{211,776,1060,1201});
                band(r,123,145,{211,599,634,778,1061,1202},{204,248,640,789,1079,1222});
                band(r,145,152,{129,198,642,789,1080,1223},{60,198,644,792,1085,1227});
                band(r,152,161,{60,198,644,792,1086,1228},{55,197,647,796,1091,1222});
                band(r,161,165,{55,197,647,797,1092,1203},{53,196,648,798,1094,1155});
                band(r,165,168,{53,196,648,798,1094,1135},{52,195,649,799,1096,1103});
                band(r,168,185,{52,195,650,800,1047,1096},{44,190,652,804,807,1105});
                band(r,185,193,{44,190,652,1106},{40,188,654,1110});
                band(r,193,221,{40,188,633,1110},{27,180,201,1135});
                band(r,221,247,{27,1136},{15,1147});
                return true;
        }
        return false;
    }

    static bool apply(int id, Bytes& data, const Bytes& centers, int w, int h, size_t room)
    {
        if (IceSurface::hasCarpet(id)) return true;
        const auto before = FloorFit::decode(data,h);
        auto rows = before;
        if (!traced(id,rows)) return true;
        for (int y = 0; y < h; ++y) {
            auto contains = [](const Edges& edges, int x) {
                return (std::upper_bound(edges.begin(),edges.end(),x)-edges.begin())%2;
            };
            const auto& row = rows[y];
            if (!row.empty() && (row.size()%2 || row.front() < 0 || row.back() > w ||
                std::adjacent_find(row.begin(),row.end(),std::greater_equal<int>()) != row.end()))
                return false;
            for (int x = 0; x < w; ++x) {
                if (centers[y*w+x] && contains(before[y],x) && !contains(row,x)) {
                    std::fprintf(stderr,"Floor %d drops center %d,%d\n",id,x,y);
                    return false;
                }
            }
        }
        data = vectors(rows,w,0);
        if (data.empty() || data.size() > room) return false;
        finishMask(data,id,w,h);
        return true;
    }
}
