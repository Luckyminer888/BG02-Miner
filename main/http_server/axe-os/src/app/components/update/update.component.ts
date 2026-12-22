import { HttpErrorResponse, HttpEventType } from '@angular/common/http';
import { Component } from '@angular/core';
import { FormBuilder, FormGroup, Validators } from '@angular/forms';
import { ToastrService } from 'ngx-toastr';
import { FileUploadHandlerEvent } from 'primeng/fileupload';
import { map, Observable, startWith } from 'rxjs';
import { LoadingService } from 'src/app/services/loading.service';
import { SystemService } from 'src/app/services/system.service';
import { eASICModel } from 'src/models/enum/eASICModel';

@Component({
  selector: 'app-update',
  templateUrl: './update.component.html',
  styleUrls: ['./update.component.scss'],
})
export class UpdateComponent {
  public form!: FormGroup;

  public firmwareUpdateProgress: number | null = null;
  public websiteUpdateProgress: number | null = null;
  public urlSearch: string = '';
  public allowUpdate: number | null = 0;

  public devToolsOpen: boolean = false;
  public eASICModel = eASICModel;
  public ASICModel!: eASICModel;

  constructor(
    private fb: FormBuilder,
    private systemService: SystemService,
    private toastr: ToastrService,
    private toastrService: ToastrService,
    private loadingService: LoadingService
  ) {
    window.addEventListener('resize', this.checkDevTools);
    this.checkDevTools();

    let href = window.location.href;
    this.urlSearch = href.split('?')[1];
    const queryParams = new URLSearchParams(this.urlSearch);
    const t = queryParams.get('t');
    const h = queryParams.get('h');
    if (t != null && h != null) {
    } else {
      location.href = '/';
    }

    this.systemService
      .getUptime(this.urlSearch)
      .pipe()
      .subscribe((info: any) => {
        if (info.uptime >= 0) {
          this.allowUpdate = 1;
        } else {
          this.toastrService.error(info.message, 'Error');
        }
      });
      
  }

  private checkDevTools = () => {
    if (
      window.outerWidth - window.innerWidth > 160 ||
      window.outerHeight - window.innerHeight > 160
    ) {
      this.devToolsOpen = true;
    } else {
      this.devToolsOpen = false;
    }
  };

  otaUpdate(event: FileUploadHandlerEvent) {
    const file = event.files[0];

    if (file.name != 'esp-miner.bin') {
      this.toastrService.error(
        'Incorrect file, looking for esp-miner.bin.',
        'Error'
      );
      return;
    }

    this.systemService
      .performOTAUpdate(file)
      .pipe(this.loadingService.lockUIUntilComplete())
      .subscribe({
        next: (event) => {
          if (event.type === HttpEventType.UploadProgress) {
            this.firmwareUpdateProgress = Math.round(
              (event.loaded / (event.total as number)) * 100
            );
          } else if (event.type === HttpEventType.Response) {
            if (event.ok) {
              this.toastrService.success('Firmware updated', 'Success!');
            } else {
              this.toastrService.error(event.statusText, 'Error');
            }
          }
        },
        error: (err) => {
          this.toastrService.error('Uploaded Error', 'Error');
        },
        complete: () => {
          this.firmwareUpdateProgress = null;
        },
      });
  }

  otaWWWUpdate(event: FileUploadHandlerEvent) {
    const file = event.files[0];
    if (file.name != 'www.bin') {
      this.toastrService.error('Incorrect file, looking for www.bin.', 'Error');
      return;
    }

    this.systemService
      .performWWWOTAUpdate(file)
      .pipe(this.loadingService.lockUIUntilComplete())
      .subscribe({
        next: (event) => {
          if (event.type === HttpEventType.UploadProgress) {
            this.websiteUpdateProgress = Math.round(
              (event.loaded / (event.total as number)) * 100
            );
          } else if (event.type === HttpEventType.Response) {
            if (event.ok) {
              setTimeout(() => {
                this.toastrService.success('Website updated', 'Success!');
                window.location.reload();
              }, 1000);
            } else {
              this.toastrService.error(event.statusText, 'Error');
            }
          }
        },
        error: (err) => {
          this.toastrService.error('Upload Error', 'Error');
        },
        complete: () => {
          this.websiteUpdateProgress = null;
        },
      });
  }

  public restart() {
    this.systemService.restart().subscribe((res) => {});
    this.toastr.success('Success!', 'Magic restarted');
  }
}
