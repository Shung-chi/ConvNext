<project xmlns="com.autoesl.autopilot.project" top="convnext_top" name="cn37_optimized">
    <includePaths/>
    <libraryPaths/>
    <Simulation>
        <SimFlow name="csim" csimMode="0" lastCsimMode="0"/>
    </Simulation>
    <files xmlns="">
        <file name="../../ConvNext/convnext_hls/test_convnext.cpp" sc="0" tb="1" cflags=" -DCN_OPT=1 -std=c++11 -Wno-unknown-pragmas" csimflags=" -Wno-unknown-pragmas" blackbox="false"/>
        <file name="ConvNext/convnext_hls/convnext.cpp" sc="0" tb="false" cflags="-std=c++11 -DCN_OPT=1" csimflags="" blackbox="false"/>
    </files>
    <solutions xmlns="">
        <solution name="solution1" status="active"/>
    </solutions>
</project>

