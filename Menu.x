#import <UIKit/UIKit.h>
#import <dispatch/dispatch.h>
#import "vcam_shared.h"
#import "vcam_menu.h"
#import "frame_publisher.h"

%ctor {
    @autoreleasepool {
        NSLog(@"[VCam] SpringBoard menu tweak loaded (by Ljx, floating launcher mode)");
        VCamStartFramePublisher();
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(NSEC_PER_SEC / 2)),
                       dispatch_get_main_queue(), ^{
            [VCamMenuPresenter installOverlay];
        });
    }
}
