import { Component, OnInit } from '@angular/core';
import { ToastrService } from 'ngx-toastr';

import { SystemService } from '../services/system.service';
import { LayoutService } from './service/app.layout.service';

@Component({
    selector: 'app-menu',
    templateUrl: './app.menu.component.html'
})
export class AppMenuComponent implements OnInit {

    model: any[] = [];

    constructor(public layoutService: LayoutService,
        private systemService: SystemService,
        private toastr: ToastrService
    ) { }

    ngOnInit() {
        this.model = [
            {
                label: 'Menu',
                items: [
                    { label: 'Dashboard', icon: 'imagic icon-SquaresFour', routerLink: ['/'] },
                    { label: 'Swarm', icon: 'imagic icon-GitFork', routerLink: ['swarm'] },
                    { label: 'Network', icon: 'imagic icon-CellTower', routerLink: ['network'] },
                    { label: 'Pool Settings', icon: 'imagic icon-pool', routerLink: ['pool'] },
                    // { label: 'Customization', icon: 'pi pi-fw pi-palette', routerLink: ['design'] },
                    { label: 'Settings', icon: 'imagic icon-GearSix', routerLink: ['settings'] },
                    { label: 'Logs', icon: 'imagic icon-Notepad', routerLink: ['logs'] },
                ]
            }
        ];
    }

    public restart() {
        this.systemService.restart().subscribe(res => {

        });
        this.toastr.success('Success!', 'Magic restarted');
    }
}
